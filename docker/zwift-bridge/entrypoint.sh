#!/bin/bash
# Starts Bluetooth, the virtual screen, its web page and the app.
set -e
mkdir -p /config/training /run/dbus
cd /config
export DISPLAY=:20 LIBGL_ALWAYS_SOFTWARE=1 QT_QUICK_BACKEND=software XDG_RUNTIME_DIR=/tmp/runtime
mkdir -p -m 700 "$XDG_RUNTIME_DIR"

# Bluetooth: BlueZ runs in here, as Unraid has none. ZWIFT_BRIDGE_BLUETOOTH=off is for tests without an adapter.
if [ "${ZWIFT_BRIDGE_BLUETOOTH:-on}" != off ]; then
    rm -f /run/dbus/pid /run/dbus/system_bus_socket
    dbus-daemon --system --fork
    /usr/libexec/bluetooth/bluetoothd &
    sleep 2
    timeout 10 bluetoothctl power on || echo "WARNING: the Bluetooth adapter could not be powered on"
fi

# The virtual screen listens inside the container only; the browser reaches it through websockify
rm -f /tmp/.X20-lock /tmp/.X11-unix/X20
security=(-SecurityTypes None)
if [ -n "$VNC_PASSWORD" ]; then
    echo "$VNC_PASSWORD" | vncpasswd -f > /tmp/vncpasswd
    chmod 600 /tmp/vncpasswd
    security=(-SecurityTypes VncAuth -PasswordFile /tmp/vncpasswd)
fi
Xvnc :20 -localhost -rfbport 5920 -geometry 1280x800 -depth 24 -AlwaysShared "${security[@]}" &
for _ in $(seq 50); do [ -S /tmp/.X11-unix/X20 ] && break; sleep 0.1; done
openbox --config-file /etc/zwift-bridge/openbox.xml &
websockify --web /usr/share/novnc "$WEB_PORT" localhost:5920 &

# The app starts a new copy of itself when a setting needs a restart: wait until none is left
trap 'pkill -INT -x qdomyos-zwift; sleep 3; exit 0' TERM INT
while true; do
    qdomyos-zwift "$@" &
    wait $! || true
    sleep 2
    while pgrep -x qdomyos-zwift > /dev/null; do sleep 2 & wait $!; done
    echo "The app has closed, starting it again"
done
