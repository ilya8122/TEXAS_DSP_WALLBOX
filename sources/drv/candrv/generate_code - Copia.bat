@echo off


@echo ************************************************
@echo * Generating code for serving specific signals *
@echo * parsed in QML files. That signals will be    *
@echo * emitted ad synchronized with CAN bus.        *
@echo ************************************************


set DB=cantools.dbc


cd /D "%~dp0"


python -m cantools generate_c_source %DB% --bit-fields --no-range-check --no-size-and-memset --no-strict --only-nodes=Colonnina --c2000 --no-floating-point-numbers

 
pause