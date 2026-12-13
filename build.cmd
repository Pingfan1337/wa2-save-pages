@echo off
setlocal
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /std:c++17 /W4 /O2 /MT /EHsc /LD /utf-8 /Fo:out\wa2.obj wa2.cpp bcrypt.lib user32.lib /link /MACHINE:X86 /DEF:wa2.def /OUT:out\d3d9.dll /IMPLIB:out\wa2.lib /DYNAMICBASE /NXCOMPAT /Brepro
if errorlevel 1 exit /b 1
"%SystemRoot%\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /target:winexe /optimize+ /codepage:65001 /out:out\CopyTo100.exe CopyTo100.cs
exit /b %errorlevel%
