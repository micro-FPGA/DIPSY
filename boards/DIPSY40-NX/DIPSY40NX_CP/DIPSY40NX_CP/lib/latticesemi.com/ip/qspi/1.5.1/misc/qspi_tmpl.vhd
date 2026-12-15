component qspi is
    port(
        a_clk_i: in std_logic;
        a_reset_n_i: in std_logic;
        int_o: out std_logic;
        qspi_io0: inout std_logic;
        qspi_io1: inout std_logic;
        qspi_io2: inout std_logic;
        qspi_io3: inout std_logic;
        sclk_o: out std_logic;
        ss_n_o: out std_logic_vector(0 to 0);
        ahbl_hsel_i: in std_logic_vector(0 to 0);
        ahbl_hready_i: in std_logic_vector(0 to 0);
        ahbl_haddr_i: in std_logic_vector(31 downto 0);
        ahbl_hburst_i: in std_logic_vector(2 downto 0);
        ahbl_hsize_i: in std_logic_vector(2 downto 0);
        ahbl_hmastlock_i: in std_logic_vector(0 to 0);
        ahbl_hprot_i: in std_logic_vector(3 downto 0);
        ahbl_htrans_i: in std_logic_vector(1 downto 0);
        ahbl_hwrite_i: in std_logic_vector(0 to 0);
        ahbl_hwdata_i: in std_logic_vector(31 downto 0);
        ahbl_hready_o: out std_logic_vector(0 to 0);
        ahbl_hrdata_o: out std_logic_vector(31 downto 0);
        ahbl_hresp_o: out std_logic_vector(0 to 0)
    );
end component;

__: qspi port map(
    a_clk_i=>,
    a_reset_n_i=>,
    int_o=>,
    qspi_io0=>,
    qspi_io1=>,
    qspi_io2=>,
    qspi_io3=>,
    sclk_o=>,
    ss_n_o=>,
    ahbl_hsel_i=>,
    ahbl_hready_i=>,
    ahbl_haddr_i=>,
    ahbl_hburst_i=>,
    ahbl_hsize_i=>,
    ahbl_hmastlock_i=>,
    ahbl_hprot_i=>,
    ahbl_htrans_i=>,
    ahbl_hwrite_i=>,
    ahbl_hwdata_i=>,
    ahbl_hready_o=>,
    ahbl_hrdata_o=>,
    ahbl_hresp_o=>
);
