component hyper is
    port(
        ahb_resetn: in std_logic;
        ahb_clock: in std_logic;
        hyper_clock: in std_logic;
        ahb_haddr: in std_logic_vector(31 downto 0);
        ahb_hwrite: in std_logic;
        ahb_hsize: in std_logic_vector(2 downto 0);
        ahb_hburst: in std_logic_vector(2 downto 0);
        ahb_hmastlock: in std_logic;
        ahb_hprot: in std_logic_vector(3 downto 0);
        ahb_htrans: in std_logic_vector(1 downto 0);
        ahb_hwdata: in std_logic_vector(31 downto 0);
        ahb_hrdata: out std_logic_vector(31 downto 0);
        ahb_hreadyout: out std_logic;
        ahb_hready: in std_logic;
        ahb_hsel: in std_logic;
        ahb_hresp: out std_logic;
        cs_n: out std_logic;
        ck: out std_logic;
        ck_n: out std_logic;
        rwds: inout std_logic;
        dq: inout std_logic_vector(7 downto 0);
        init_done: out std_logic;
        debug: out std_logic_vector(19 downto 0);
        trig: out std_logic;
        reset_n: out std_logic
    );
end component;

__: hyper port map(
    ahb_resetn=>,
    ahb_clock=>,
    hyper_clock=>,
    ahb_haddr=>,
    ahb_hwrite=>,
    ahb_hsize=>,
    ahb_hburst=>,
    ahb_hmastlock=>,
    ahb_hprot=>,
    ahb_htrans=>,
    ahb_hwdata=>,
    ahb_hrdata=>,
    ahb_hreadyout=>,
    ahb_hready=>,
    ahb_hsel=>,
    ahb_hresp=>,
    cs_n=>,
    ck=>,
    ck_n=>,
    rwds=>,
    dq=>,
    init_done=>,
    debug=>,
    trig=>,
    reset_n=>
);
