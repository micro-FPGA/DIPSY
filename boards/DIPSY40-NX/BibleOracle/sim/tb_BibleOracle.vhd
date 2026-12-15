--------------------------------------------------------------------------------
-- tb_BibleOracle.vhd - runs several oracles side by side at a reduced clock
--
-- Each instance gets a bouncing button press; fixed verse indices exercise the
-- first verse, the last verse (end of the chapter scan) and a few others, the
-- last instance uses the real free running counter. A UART receiver prints
-- every line, and the LED PWM duty is measured during the result display.
--------------------------------------------------------------------------------
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity tb_BibleOracle is
end entity tb_BibleOracle;

architecture sim of tb_BibleOracle is
    constant C_CLK_HZ : positive := 100_000;     -- 1 ms = 100 clocks
    constant C_BAUD   : positive := 10_000;      -- 10 clocks per bit
    constant TCLK     : time     := 10 us;
    type t_int_arr is array (natural range <>) of integer;
    constant C_IDX    : t_int_arr := (0, 36803, 12345, 18341, 31102, 36766, -1);

    signal clk      : std_logic := '0';
    signal done_all : boolean   := false;
begin
    clk <= not clk after TCLK / 2 when not done_all else '0';

    g_dut : for k in C_IDX'range generate
        signal btn       : std_logic := '1';
        signal r, g, b   : std_logic;
        signal tx        : std_logic;
    begin
        dut : entity work.BibleOracle
            generic map (G_CLK_HZ => C_CLK_HZ, G_BAUD => C_BAUD,
                         G_ROLL_MS => 20, G_SHOW_MS => 200, G_FIXED_IDX => C_IDX(k))
            port map (clk => clk, BTN => btn, RED => r, GREEN => g, BLUE => b, TXD => tx);

        p_stim : process
        begin
            wait for (5 + k * 7) * 1 ms;
            for i in 1 to 3 loop                     -- contact bounce
                btn <= '0'; wait for 1 ms;
                btn <= '1'; wait for 1 ms;
            end loop;
            btn <= '0'; wait for 30 ms;
            btn <= '1';
            wait;
        end process p_stim;

        p_rx : process
            variable line_s : string(1 to 100);
            variable n      : natural := 0;
            variable byte   : std_logic_vector(7 downto 0);
        begin
            loop
                wait until falling_edge(tx);
                wait for 15 * TCLK;                  -- middle of bit 0
                for i in 0 to 7 loop
                    byte(i) := tx;
                    wait for 10 * TCLK;
                end loop;
                assert tx = '1' report "DUT" & integer'image(k) & ": stop bit error" severity error;
                if byte = x"0A" then
                    if n > 0 then
                        report "DUT" & integer'image(k) & " UART: " & line_s(1 to n);
                    end if;
                    n := 0;
                elsif byte /= x"0D" then
                    n := n + 1;
                    line_s(n) := character'val(to_integer(unsigned(byte)));
                end if;
            end loop;
        end process p_rx;

        p_led : process
            variable cr, cg, cb : natural := 0;
        begin
            wait for (5 + k * 7 + 80) * 1 ms;        -- inside the 200 ms result display
            wait until rising_edge(clk);
            for i in 1 to 256 loop
                if r = '0' then cr := cr + 1; end if;
                if g = '0' then cg := cg + 1; end if;
                if b = '0' then cb := cb + 1; end if;
                wait until rising_edge(clk);
            end loop;
            report "DUT" & integer'image(k) & " LED duty R=" & integer'image(cr) &
                   " G=" & integer'image(cg) & " B=" & integer'image(cb);
            wait;
        end process p_led;
    end generate g_dut;

    p_end : process
    begin
        wait for 220 ms;
        report "Simulation complete";
        done_all <= true;
        wait;
    end process p_end;
end architecture sim;
