--------------------------------------------------------------------------------
-- uart_tx.vhd - 8N1 UART transmitter
--
-- A byte is accepted when i_valid = '1' and o_busy = '0'; o_busy goes high on
-- the same edge and stays high until the stop bit has been sent.
--------------------------------------------------------------------------------
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity uart_tx is
    generic (
        G_CLK_HZ : positive := 25_000_000;
        G_BAUD   : positive := 115_200
    );
    port (
        clk     : in  std_logic;
        i_data  : in  std_logic_vector(7 downto 0);
        i_valid : in  std_logic;
        o_busy  : out std_logic;
        o_tx    : out std_logic
    );
end entity uart_tx;

architecture rtl of uart_tx is
    constant C_DIV : positive := G_CLK_HZ / G_BAUD;
    signal baud_cnt : natural range 0 to C_DIV - 1 := 0;
    signal shreg    : std_logic_vector(9 downto 0) := (others => '1');
    signal bits     : natural range 0 to 10 := 0;
begin
    o_busy <= '1' when bits /= 0 else '0';
    o_tx   <= shreg(0);

    p_tx : process (clk)
    begin
        if rising_edge(clk) then
            if bits = 0 then
                if i_valid = '1' then
                    shreg    <= '1' & i_data & '0';   -- stop, data LSB first, start
                    bits     <= 10;
                    baud_cnt <= 0;
                end if;
            elsif baud_cnt = C_DIV - 1 then
                baud_cnt <= 0;
                shreg    <= '1' & shreg(9 downto 1);
                bits     <= bits - 1;
            else
                baud_cnt <= baud_cnt + 1;
            end if;
        end if;
    end process p_tx;
end architecture rtl;
