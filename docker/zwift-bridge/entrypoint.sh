#!/bin/bash
# Starts Bluetooth and the app, which serves the web page itself.
set -e
mkdir -p /config/training /run/dbus
cd /config
# The app draws its window nowhere: it is used through its web page on WEB_PORT. VNC_PASSWORD is the name of the
# password in older setups
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software XDG_RUNTIME_DIR=/tmp/runtime
export ZWIFT_BRIDGE_WEB_PORT="$WEB_PORT" ZWIFT_BRIDGE_WEB_PASSWORD="${WEB_PASSWORD:-$VNC_PASSWORD}"
mkdir -p -m 700 "$XDG_RUNTIME_DIR"

# Bluetooth: BlueZ runs in here, as Unraid has none. ZWIFT_BRIDGE_BLUETOOTH=off is for tests without an adapter.
if [ "${ZWIFT_BRIDGE_BLUETOOTH:-on}" != off ]; then
    rm -f /run/dbus/pid /run/dbus/system_bus_socket
    dbus-daemon --system --fork
    /usr/libexec/bluetooth/bluetoothd &
    sleep 2
    timeout 10 bluetoothctl power on || echo "WARNING: the Bluetooth adapter could not be powered on"
fi

# The app starts a new copy of itself when a setting needs a restart: wait until none is left
trap 'pkill -INT -x qdomyos-zwift; sleep 3; exit 0' TERM INT
while true; do
    qdomyos-zwift "$@" &
    wait $! || true
    sleep 2
    while pgrep -x qdomyos-zwift > /dev/null; do sleep 2 & wait $!; done
    echo "The app has closed, starting it again"
done
