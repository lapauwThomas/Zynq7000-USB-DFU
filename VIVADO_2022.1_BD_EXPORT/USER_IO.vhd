----------------------------------------------------------------------------------
-- Company: 
-- Engineer: 
-- 
-- Create Date: 06/06/2025 12:30:26 PM
-- Design Name: 
-- Module Name: USER_IO - Behavioral
-- Project Name: 
-- Target Devices: 
-- Tool Versions: 
-- Description: 
-- 
-- Dependencies: 
-- 
-- Revision:
-- Revision 0.01 - File Created
-- Additional Comments:
-- 
----------------------------------------------------------------------------------


library IEEE;
use IEEE.STD_LOGIC_1164.ALL;

-- Uncomment the following library declaration if using
-- arithmetic functions with Signed or Unsigned values
--use IEEE.NUMERIC_STD.ALL;

-- Uncomment the following library declaration if instantiating
-- any Xilinx leaf cells in this code.
--library UNISIM;
--use UNISIM.VComponents.all;

entity USER_IO is
    Port ( GPIO_i : in STD_LOGIC_VECTOR (31 downto 0);
           GPIO_t : in STD_LOGIC_VECTOR (31 downto 0);
           GPIO_o : out STD_LOGIC_VECTOR (31 downto 0);
           KEY1 : in STD_LOGIC;
           KEY2 : in STD_LOGIC;
           KEY3 : in STD_LOGIC;
           KEY4 : in STD_LOGIC;
           LED1 : out STD_LOGIC;
           LED2 : out STD_LOGIC;
           LED3 : out STD_LOGIC;
           LED4 : out STD_LOGIC);
end USER_IO;

architecture Behavioral of USER_IO is

begin

LED1 <= GPIO_i(16);
LED2 <= GPIO_i(17);
LED3 <= GPIO_i(18);
LED4 <= GPIO_i(19);

GPIO_o(0) <= KEY1;
GPIO_o(1) <= KEY2;
GPIO_o(2) <= KEY3;
GPIO_o(3) <= KEY4;

end Behavioral;
