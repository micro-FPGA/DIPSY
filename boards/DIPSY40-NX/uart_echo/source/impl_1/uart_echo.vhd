library ieee;
use ieee.std_logic_1164.all;

entity passthrough is
    port (
	    R : out std_logic;
	    G : out std_logic;
	    B : out std_logic;

        rxd : in  std_logic;
        txd : out std_logic
    );
end entity passthrough;

architecture rtl of passthrough is
begin
    B <= '1';
	G <= '1';
	R <= rxd;
	
    txd <= rxd;

end architecture rtl;