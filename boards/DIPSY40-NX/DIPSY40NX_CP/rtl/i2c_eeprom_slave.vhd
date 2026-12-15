-- ============================================================================
-- i2c_eeprom_slave: I2C target that behaves like a 256-byte EEPROM (24C02).
--
-- SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
-- SPDX-License-Identifier: MIT
--
-- Protocol (same as a 24C02):
--   write : S  ADDR+W  A  word-addr  A  data  A  data  A ...  P
--   read  : S  ADDR+R  A  data  A  data  A ... data  N  P      (from pointer)
--   random read : S ADDR+W A word-addr A  Sr ADDR+R A data ... N P
-- The address pointer auto-increments after every byte read or written and
-- wraps from 0xFF to 0x00. There is no write-cycle busy time and no page
-- wrap: writes take effect immediately.
--
-- Memory initial contents: byte n = n (0x00, 0x01, ... 0xFF), so reads give
-- a recognisable pattern before anything is written.
--
-- Timing: SCL and SDA are synchronised and glitch-filtered in clk_i. clk_i
-- must be at least ~20x the SCL frequency (8 MHz is enough for 400 kHz); the
-- DIPSY-40NX clkos (18 MHz) or clkop (90 MHz) both work.
-- No clock stretching: SCL is input only.
--
-- Pins: sda_io is open-drain (drives '0' or 'Z'); SCL and SDA need pull-ups
-- (PULLMODE=UP on the FPGA pins is enough for a short loopback).
-- ============================================================================

library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity i2c_eeprom_slave is
    generic (
        I2C_ADDR : std_logic_vector(6 downto 0) := "1010000"   -- 0x50
    );
    port (
        clk_i      : in    std_logic;
        rst_n_i    : in    std_logic;
        scl_i      : in    std_logic;
        sda_io     : inout std_logic;
        selected_o : out   std_logic   -- '1' while this device is addressed
    );
end entity i2c_eeprom_slave;

architecture rtl of i2c_eeprom_slave is

    type mem_t is array (0 to 255) of std_logic_vector(7 downto 0);

    function mem_init return mem_t is
        variable m : mem_t;
    begin
        for i in 0 to 255 loop
            m(i) := std_logic_vector(to_unsigned(i, 8));
        end loop;
        return m;
    end function;

    signal mem : mem_t := mem_init;

    type state_t is (S_IDLE, S_RX, S_ACK_OUT, S_TX, S_ACK_IN, S_WAIT_STOP);
    type rx_kind_t is (K_ADDR, K_WADDR, K_WDATA);

    -- input synchronisers + glitch filters
    signal scl_sync, sda_sync : std_logic_vector(2 downto 0) := (others => '1');
    signal scl_f, sda_f       : std_logic := '1';
    signal scl_d, sda_d       : std_logic := '1';

    signal scl_rise, scl_fall : std_logic;
    signal start_det, stop_det : std_logic;

    signal state    : state_t := S_IDLE;
    signal rx_kind  : rx_kind_t := K_ADDR;
    signal bitcnt   : unsigned(3 downto 0) := (others => '0');
    signal shreg    : std_logic_vector(7 downto 0) := (others => '0');
    signal rw       : std_logic := '0';
    signal ack_in   : std_logic := '0';
    signal ptr      : unsigned(7 downto 0) := (others => '0');
    signal sda_oe   : std_logic := '0';

    -- memory ports
    signal we       : std_logic := '0';
    signal waddr    : unsigned(7 downto 0) := (others => '0');
    signal wdata    : std_logic_vector(7 downto 0) := (others => '0');
    signal rd_data  : std_logic_vector(7 downto 0) := (others => '0');

begin

    -- open-drain SDA
    sda_io <= '0' when sda_oe = '1' else 'Z';

    selected_o <= '1' when state = S_ACK_OUT or state = S_TX or state = S_ACK_IN
                         or (state = S_RX and rx_kind /= K_ADDR) else '0';

    ---------------------------------------------------------------------------
    -- Synchronise and filter SCL/SDA: a new level is taken only after it has
    -- been stable for 3 clocks.
    ---------------------------------------------------------------------------
    p_filter : process (clk_i)
    begin
        if rising_edge(clk_i) then
            scl_sync <= scl_sync(1 downto 0) & to_x01(scl_i);
            sda_sync <= sda_sync(1 downto 0) & to_x01(sda_io);
            if scl_sync = "111" then
                scl_f <= '1';
            elsif scl_sync = "000" then
                scl_f <= '0';
            end if;
            if sda_sync = "111" then
                sda_f <= '1';
            elsif sda_sync = "000" then
                sda_f <= '0';
            end if;
            scl_d <= scl_f;
            sda_d <= sda_f;
        end if;
    end process;

    scl_rise  <= scl_f and not scl_d;
    scl_fall  <= scl_d and not scl_f;
    start_det <= scl_f and scl_d and sda_d and not sda_f;   -- SDA falls, SCL high
    stop_det  <= scl_f and scl_d and sda_f and not sda_d;   -- SDA rises, SCL high

    ---------------------------------------------------------------------------
    -- Protocol state machine
    ---------------------------------------------------------------------------
    p_fsm : process (clk_i)
    begin
        if rising_edge(clk_i) then
            we <= '0';
            if rst_n_i = '0' then
                state  <= S_IDLE;
                sda_oe <= '0';
                bitcnt <= (others => '0');
                ptr    <= (others => '0');
            elsif start_det = '1' then              -- START or repeated START
                state   <= S_RX;
                rx_kind <= K_ADDR;
                bitcnt  <= (others => '0');
                sda_oe  <= '0';
            elsif stop_det = '1' then
                state  <= S_IDLE;
                sda_oe <= '0';
            else
                case state is

                    when S_IDLE | S_WAIT_STOP =>
                        sda_oe <= '0';

                    -- receive 8 bits (address, word address or data)
                    when S_RX =>
                        if scl_rise = '1' and bitcnt < 8 then
                            shreg  <= shreg(6 downto 0) & sda_f;
                            bitcnt <= bitcnt + 1;
                        end if;
                        if scl_fall = '1' and bitcnt = 8 then
                            case rx_kind is
                                when K_ADDR =>
                                    if shreg(7 downto 1) = I2C_ADDR then
                                        rw     <= shreg(0);
                                        sda_oe <= '1';          -- ACK
                                        state  <= S_ACK_OUT;
                                    else
                                        state  <= S_WAIT_STOP;  -- not for us
                                    end if;
                                when K_WADDR =>
                                    ptr    <= unsigned(shreg);
                                    sda_oe <= '1';
                                    state  <= S_ACK_OUT;
                                when K_WDATA =>
                                    we     <= '1';
                                    waddr  <= ptr;
                                    wdata  <= shreg;
                                    ptr    <= ptr + 1;
                                    sda_oe <= '1';
                                    state  <= S_ACK_OUT;
                            end case;
                        end if;

                    -- we hold SDA low during the 9th clock
                    when S_ACK_OUT =>
                        if scl_fall = '1' then
                            bitcnt <= (others => '0');
                            if rx_kind = K_ADDR and rw = '1' then
                                shreg  <= rd_data;          -- first read byte
                                sda_oe <= not rd_data(7);
                                state  <= S_TX;
                            else
                                sda_oe <= '0';
                                state  <= S_RX;
                                if rx_kind = K_ADDR then
                                    rx_kind <= K_WADDR;
                                else
                                    rx_kind <= K_WDATA;
                                end if;
                            end if;
                        end if;

                    -- send 8 bits, MSB first; next bit goes out after each SCL fall
                    when S_TX =>
                        if scl_fall = '1' then
                            if bitcnt = 7 then
                                sda_oe <= '0';              -- release for master ACK
                                ptr    <= ptr + 1;
                                state  <= S_ACK_IN;
                            else
                                shreg  <= shreg(6 downto 0) & '1';
                                sda_oe <= not shreg(6);
                                bitcnt <= bitcnt + 1;
                            end if;
                        end if;

                    -- master ACK (continue) or NACK (last byte)
                    when S_ACK_IN =>
                        if scl_rise = '1' then
                            ack_in <= not sda_f;
                        end if;
                        if scl_fall = '1' then
                            if ack_in = '1' then
                                shreg  <= rd_data;
                                sda_oe <= not rd_data(7);
                                bitcnt <= (others => '0');
                                state  <= S_TX;
                            else
                                state  <= S_WAIT_STOP;
                            end if;
                        end if;

                end case;
            end if;
        end if;
    end process;

    ---------------------------------------------------------------------------
    -- 256 x 8 memory, synchronous read (fits EBR or distributed RAM)
    ---------------------------------------------------------------------------
    p_mem : process (clk_i)
    begin
        if rising_edge(clk_i) then
            if we = '1' then
                mem(to_integer(waddr)) <= wdata;
            end if;
            rd_data <= mem(to_integer(ptr));
        end if;
    end process;

end architecture rtl;
