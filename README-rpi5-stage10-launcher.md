# Stage 10 — native Raspberry Pi desktop launcher

Standalone against the existing Pi 5 port at 7d43a56. No other performance
or effects patches are required. No game data, extra audio library, or change
to the existing runner is included.

Install the standard Debian/Raspberry Pi OS GUI module if needed:

    sudo apt install python3-tk

Build the game as usual, then start the launcher from the source directory:

    ./launch-rpi5.py

Or preselect the installed game data:

    ./launch-rpi5.py "$HOME/Jogos/No One Lives Forever"

The launcher offers GLES/software rendering, windowed/fullscreen desktop,
interface resolution, internal GPU resolution scale, height and reflection
caps, CPU/GPU skinning and vertical sync. Recommended defaults are GLES,
CPU skinning, fullscreen, 640x480 UI and 75% GPU resolution. Changing GPU
resolution does not change the original game's authored data.

If the optional Stage 7 source marker is installed, the launcher also offers
anisotropy, MSAA (1 means off) and trilinear filtering. These only take effect
after rebuilding the executable with Stage 7. Otherwise the launcher does
not assume or require that functionality. It does not expose a frame-limit
setting because the baseline Linux backend does not implement LT_MAXFPS.

Settings live under XDG_CONFIG_HOME/nolf1/rpi5-launcher.json (normally
~/.config/nolf1/). Play saves the settings and starts the existing run-rpi5.sh
with the selected game folder. The runner continues to validate the game data,
manage the private writable profile, and select the native executable and server
module. The original installation is not modified. The latest GUI-started run's
output is in XDG_STATE_HOME/nolf1/rpi5-launcher.log (normally ~/.local/state/nolf1/).

For terminal or script use (no display or Tk needed):

    ./launch-rpi5.py --print-command "$HOME/Jogos/No One Lives Forever"
    ./launch-rpi5.py --run "$HOME/Jogos/No One Lives Forever"

Asset-free tests:

    python3 engine/linux/test-launcher.py

The launcher is deliberately separate from the game's original in-game options;
it selects launch-time renderer controls and does not replace the game menus.
