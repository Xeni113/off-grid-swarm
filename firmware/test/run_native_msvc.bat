@echo off
REM Build and run the native Unity test suite with MSVC.
REM Use this on hosts where PlatformIO's native env cannot find gcc/g++
REM (e.g. Windows ARM64 with only VS BuildTools installed).
REM Usage: from firmware/ run:  test\run_native_msvc.bat

call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto :failed

if not exist build_native mkdir build_native

cl /nologo /std:c++17 /DTARGET_NATIVE /EHsc ^
    /I. /Iinclude /Isrc /Itest ^
    /I.pio\libdeps\native\ArduinoJson\src ^
    /I.pio\libdeps\native\Unity\src ^
    test\test_native.cpp ^
    src\config_manager.cpp ^
    src\power_manager.cpp ^
    src\sensor_manager.cpp ^
    src\drivers\ms5837.cpp ^
    src\drivers\bme280.cpp ^
    src\packet_manager.cpp ^
    src\lora_manager.cpp ^
    src\telemetry_manager.cpp ^
    src\mesh_security.cpp ^
    src\crypto\chacha20poly1305.cpp ^
    src\asset_protection\nmea_parser.cpp ^
    src\asset_protection\gps_interface.cpp ^
    src\asset_protection\movement_analyzer\movement_analyzer.cpp ^
    src\asset_protection\tamper_manager\tamper_manager.cpp ^
    src\asset_protection\geofence_manager\geofence_manager.cpp ^
    src\asset_protection\node_recovery_database\node_recovery_database.cpp ^
    src\asset_protection\recovery_manager\recovery_manager.cpp ^
    src\asset_protection\battery_recovery_manager\battery_recovery_manager.cpp ^
    .pio\libdeps\native\Unity\src\unity.c ^
    /Fe:build_native\test_native.exe ^
    /Fo:build_native\
if errorlevel 1 goto :failed

build_native\test_native.exe
exit /b %errorlevel%

:failed
echo [run_native_msvc] BUILD FAILED
exit /b 1
