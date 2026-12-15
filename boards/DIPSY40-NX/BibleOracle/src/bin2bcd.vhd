--------------------------------------------------------------------------------
-- bin2bcd.vhd - iterative 16-bit binary to 5 BCD digits (repeated subtraction)
--
-- Pulse i_start with i_bin valid; o_done goes high (and stays high) when the
-- digits are ready, at most ~45 clocks later. o_digits(19:16) = ten-thousands,
-- o_digits(3:0) = ones.
--------------------------------------------------------------------------------
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity bin2bcd is
    port (
        clk      : in  std_logic;
        i_start  : in  std_logic;
        i_bin    : in  unsigned(15 downto 0);
        o_digits : out std_logic_vector(19 downto 0);
        o_done   : out std_logic
    );
end entity bin2bcd;

architecture rtl of bin2bcd is
    type t_w is array (0 to 3) of unsigned(15 downto 0);
    constant C_W : t_w := (to_unsigned(10000, 16), to_unsigned(1000, 16),
                           to_unsigned(100, 16),   to_unsigned(10, 16));
    type t_d is array (0 to 4) of unsigned(3 downto 0);
    signal rem_v : unsigned(15 downto 0) := (others => '0');
    signal dig   : t_d := (others => (others => '0'));
    signal k     : natural range 0 to 4 := 4;
    signal busy  : std_logic := '0';
    signal done  : std_logic := '0';
begin
    o_done   <= done;
    o_digits <= std_logic_vector(dig(0)) & std_logic_vector(dig(1)) & std_logic_vector(dig(2)) &
                std_logic_vector(dig(3)) & std_logic_vector(dig(4));

    p_conv : process (clk)
    begin
        if rising_edge(clk) then
            if i_start = '1' then
                rem_v <= i_bin;
                dig   <= (others => (others => '0'));
                k     <= 0;
                busy  <= '1';
                done  <= '0';
            elsif busy = '1' then
                if k = 4 then
                    dig(4) <= rem_v(3 downto 0);
                    busy   <= '0';
                    done   <= '1';
                elsif rem_v >= C_W(k) then
                    rem_v  <= rem_v - C_W(k);
                    dig(k) <= dig(k) + 1;
                else
                    k <= k + 1;
                end if;
            end if;
        end if;
    end process p_conv;
end architecture rtl;
