# Zwift Bridge on Unraid

The app without a screen, used through its own web page on a computer, tablet or phone. The page has the tiles, + / -
buttons, workouts, history and settings of the Windows and macOS apps.

## Install

1. In Unraid, install the **Compose Manager** plugin, add a stack named `zwift-bridge` and paste
   [docker-compose.yml](docker-compose.yml) into it. Set your time zone, and another `WEB_PORT` if 6080 is taken.
2. Press **Compose Up**. The first start builds the app, which takes roughly 5 to 20 minutes.
3. Open `http://<server address>:6080`.

To update to the newest code, use **Update Stack** with a rebuild, or run `docker compose build --pull` and then
`docker compose up -d` in the folder of the stack.

The page has no password unless you set `WEB_PASSWORD` (`VNC_PASSWORD` of older setups still works). Anyone who can open
it can move the belt, so keep it on your home network or Tailscale. The charts and the map load their drawing code from
the internet.

## Not on the page

Video that plays along with a workout, the spoken and sound cues (the server has no speaker), the Strava and
Intervals.icu sign-ins (this build has no keys for them), and the wizard: its choices are in Settings. The page is in
English, the tiles and messages of the app follow **App Language**.

## Files

Everything is in `/mnt/user/appdata/zwift-bridge`:

- `training/`: your workouts. Drop `.zwo` files here, they appear in the app without a restart.
- `fit/`: the recorded runs.
- `gpx/`, `profiles/`, `settings/`: routes, profiles and saved settings.
- `.config/`: the settings.

## Run a workout

1. Turn on the treadmill and close any other app connected to it. It accepts one connection at a time.
2. Open the page and wait for the treadmill to connect, then pair Zwift with **KICKR RUN**.
3. Press **Start** in Zwift Bridge, choose a workout and press **Start Workout**. Once the belt moves it follows the
   speeds of the workout, up to **Max. Speed** (20 km/h unless you change it in Settings > Treadmill Options). If the
   belt does not start by itself, start it on the treadmill.
4. Start the same workout in Zwift at the same time.

Set the same paces in Zwift and in Settings > Training Program Options, or the two will not agree on the speed.
Stand on the side rails until the belt moves, and use the safety key: it is the only real emergency stop.

## Bluetooth

The container runs its own BlueZ, so nothing else on the server may use the adapter. If the log says that the
adapter could not be powered on, check that `ls /sys/class/bluetooth` lists `hci0` on the server, and that
`cat /sys/class/bluetooth/hci0/rfkill*/soft` gives 0.

`ZWIFT_BRIDGE_BLUETOOTH=off` starts the app without Bluetooth, to look at the page only.
