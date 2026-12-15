library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity tb_i2c_eeprom_slave is
end entity;

architecture sim of tb_i2c_eeprom_slave is
    constant CLK_PER : time := 55.555 ns;     -- 18 MHz
    constant Q       : time := 625 ns;        -- quarter of a 400 kHz SCL period

    signal clk   : std_logic := '0';
    signal rst_n : std_logic := '0';
    signal scl   : std_logic;
    signal sda   : std_logic;
    signal m_scl : std_logic := 'Z';
    signal m_sda : std_logic := 'Z';
    signal sel   : std_logic;
    signal errors : natural := 0;

    component i2c_eeprom_slave is
        port (clk_i : in std_logic; rst_n_i : in std_logic; scl_i : in std_logic;
              sda_io : inout std_logic; selected_o : out std_logic);
    end component;
begin
    clk <= not clk after CLK_PER / 2;
    scl <= 'H';           -- pull-ups
    sda <= 'H';
    scl <= m_scl;
    sda <= m_sda;

    dut : i2c_eeprom_slave
        port map (clk_i => clk, rst_n_i => rst_n, scl_i => scl, sda_io => sda, selected_o => sel);

    p_master : process
        variable ack : boolean;
        variable b   : std_logic_vector(7 downto 0);
        variable errs : natural := 0;

        procedure start is
        begin
            m_sda <= 'Z'; m_scl <= 'Z'; wait for Q;
            m_sda <= '0'; wait for Q;
            m_scl <= '0'; wait for Q;
        end procedure;

        procedure rstart is
        begin
            m_sda <= 'Z'; wait for Q;
            m_scl <= 'Z'; wait for Q;
            m_sda <= '0'; wait for Q;
            m_scl <= '0'; wait for Q;
        end procedure;

        procedure stop is
        begin
            m_sda <= '0'; wait for Q;
            m_scl <= 'Z'; wait for Q;
            m_sda <= 'Z'; wait for 2 * Q;
        end procedure;

        procedure write_byte(d : std_logic_vector(7 downto 0); a : out boolean) is
        begin
            for i in 7 downto 0 loop
                if d(i) = '1' then m_sda <= 'Z'; else m_sda <= '0'; end if;
                wait for Q;
                m_scl <= 'Z'; wait for 2 * Q;
                m_scl <= '0'; wait for Q;
            end loop;
            m_sda <= 'Z'; wait for Q;
            m_scl <= 'Z'; wait for Q;
            a := to_x01(sda) = '0';
            wait for Q;
            m_scl <= '0'; wait for Q;
        end procedure;

        procedure read_byte(d : out std_logic_vector(7 downto 0); send_ack : boolean) is
        begin
            m_sda <= 'Z';
            for i in 7 downto 0 loop
                wait for Q;
                m_scl <= 'Z'; wait for Q;
                d(i) := to_x01(sda);
                wait for Q;
                m_scl <= '0'; wait for Q;
            end loop;
            if send_ack then m_sda <= '0'; else m_sda <= 'Z'; end if;
            wait for Q;
            m_scl <= 'Z'; wait for 2 * Q;
            m_scl <= '0'; wait for Q;
            m_sda <= 'Z';
        end procedure;

        procedure check(name : string; got, exp : std_logic_vector(7 downto 0)) is
        begin
            if got /= exp then
                report name & ": got 0x" & to_hstring(got) & " expected 0x" & to_hstring(exp) severity error;
                errs := errs + 1;
            else
                report name & ": 0x" & to_hstring(got) & " ok";
            end if;
        end procedure;

        procedure check_ack(name : string; got, exp : boolean) is
        begin
            if got /= exp then
                report name & ": ACK=" & boolean'image(got) & " expected " & boolean'image(exp) severity error;
                errs := errs + 1;
            else
                report name & ": ACK=" & boolean'image(got) & " ok";
            end if;
        end procedure;

    begin
        wait for 1 us;
        rst_n <= '1';
        wait for 2 us;

        -- 1) i2cdetect-style probe: 1-byte read at 0x50 (initial pattern: mem(0)=0x00)
        start; write_byte(x"A1", ack); check_ack("probe 0x50", ack, true);
        read_byte(b, false); check("probe read byte", b, x"00"); stop;

        -- 2) probe a wrong address 0x51: must NACK
        start; write_byte(x"A3", ack); check_ack("probe 0x51", ack, false); stop;

        -- 3) write 0xA5 0x5A 0xC3 starting at word address 0x10
        start;
        write_byte(x"A0", ack); check_ack("write addr", ack, true);
        write_byte(x"10", ack); check_ack("word addr", ack, true);
        write_byte(x"A5", ack); check_ack("data0", ack, true);
        write_byte(x"5A", ack); check_ack("data1", ack, true);
        write_byte(x"C3", ack); check_ack("data2", ack, true);
        stop;

        -- 4) random read of 4 bytes from 0x10 with repeated start
        start;
        write_byte(x"A0", ack); check_ack("rr addr W", ack, true);
        write_byte(x"10", ack); check_ack("rr word addr", ack, true);
        rstart;
        write_byte(x"A1", ack); check_ack("rr addr R", ack, true);
        read_byte(b, true);  check("rr 0x10", b, x"A5");
        read_byte(b, true);  check("rr 0x11", b, x"5A");
        read_byte(b, true);  check("rr 0x12", b, x"C3");
        read_byte(b, false); check("rr 0x13 (initial pattern)", b, x"13");
        stop;

        -- 5) current-address read continues at 0x14
        start; write_byte(x"A1", ack); check_ack("cur addr R", ack, true);
        read_byte(b, false); check("cur 0x14", b, x"14"); stop;

        -- 6) wrap-around: write at 0xFF then 0x00
        start; write_byte(x"A0", ack); write_byte(x"FF", ack);
        write_byte(x"11", ack); write_byte(x"22", ack); check_ack("wrap data", ack, true); stop;
        start; write_byte(x"A0", ack); write_byte(x"FF", ack); rstart; write_byte(x"A1", ack);
        read_byte(b, true); check("wrap 0xFF", b, x"11");
        read_byte(b, false); check("wrap 0x00", b, x"22"); stop;

        if errs = 0 then
            report "TEST PASSED" severity note;
        else
            report "TEST FAILED, errors: " & integer'image(errs) severity error;
        end if;
        std.env.finish;
    end process;
end architecture;
