@echo off
rem Simulate tb_BibleOracle with Vivado xsim (the Lattice Questa license has expired)
set V=G:\AMDDesignTools\2025.2\Vivado\bin
if not exist "%~dp0xsim" mkdir "%~dp0xsim"
cd /d "%~dp0xsim"
call %V%\xvhdl.bat ..\..\src\bible_oracle_pkg.vhd ..\..\src\uart_tx.vhd ..\..\src\bin2bcd.vhd ..\..\src\BibleOracle.vhd ..\tb_BibleOracle.vhd || exit /b 1
call %V%\xelab.bat -debug off tb_BibleOracle -s tb || exit /b 1
echo run 230 ms> run.tcl
echo quit>> run.tcl
call %V%\xsim.bat tb -tclbatch run.tcl
