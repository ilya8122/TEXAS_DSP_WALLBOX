echo "************************************************"
echo "* Generating code for serving specific signals *"
echo "* parsed in QML files. That signals will be    *"
echo "* emitted ad synchronized with CAN bus.        *"
echo "************************************************"

DB=cantools.dbc

cd "$( dirname "${BASH_SOURCE[0]}" )"

cantools generate_c_source $DB --bit-fields --no-range-check --no-size-and-memset --no-strict --only-nodes=Colonnina --c2000 --no-floating-point-numbers 

read  -n 1 -p "Press enter to close" mainmenuinput
