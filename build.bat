@echo off
setlocal

set INCLUDE=include;%INCLUDE%

cl -W4 -wd4201 -wd4100 -wd4189 -wd4505 -wd4530 server.cpp /link Ws2_32.lib
cl -W4 -wd4201 -wd4100 -wd4189 -wd4505 -wd4530 client.cpp /link Ws2_32.lib
