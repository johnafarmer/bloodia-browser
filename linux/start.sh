#!/bin/sh
# Starts Bloodia from the folder this lies in: bloodia [--fresh] [URL]
# Everything is kept in ~/.local/share/bloodia, or in the folder BLOODIA_PROFILE names. --fresh starts with an empty
# profile that is removed at the end.
set -eu
here="$(dirname "$(readlink -f "$0")")"

fresh=''
if [ "${1:-}" = --fresh ]; then fresh=1; shift; fi
case "${1:-}" in -*) echo "usage: bloodia [--fresh] [URL]" >&2; exit 2 ;; esac
[ $# -eq 0 ] || export BLOODIA_URL="$1"

if [ -n "${WAYLAND_DISPLAY:-}" ] && [ "${XDG_SESSION_TYPE:-}" != x11 ]; then
  platform=wayland
  unset DISPLAY
elif [ -n "${DISPLAY:-}" ]; then
  platform=x11
  unset WAYLAND_DISPLAY
else
  echo "Bloodia needs a Wayland or X11 display" >&2
  exit 1
fi

store=''
if [ -n "$fresh" ]; then
  # A profile that is thrown away has no secrets worth asking the desktop's keyring for.
  store=--password-store=basic
  profile="$(mktemp -d)"
  trap 'rm -rf "$profile"' EXIT
else
  # The same folder as in store/folders.blood.
  case "${XDG_DATA_HOME:-}" in /*) data="$XDG_DATA_HOME" ;; *) data="$HOME/.local/share" ;; esac
  profile="${BLOODIA_PROFILE:-$data/bloodia}"
  (umask 077; mkdir -p "$profile")
  profile="$(readlink -f "$profile")"
fi
# The engine keeps both files open as long as it runs. The first keeps a second Bloodia away from the profile, the other
# keeps a new build from replacing this one.
exec 8>"$profile/lock" 9<"$here/start.lock"
flock -n 8 || { echo "Bloodia is already open with the profile in $profile" >&2; exit 1; }
flock -s 9

# Ubuntu 24.04 needs a file that names this engine. Without it the engine ends with a message that does not say so.
if [ "$(cat /proc/sys/kernel/apparmor_restrict_unprivileged_userns 2>/dev/null || echo 0)" = 1 ] &&
  ! grep -qsF "$here/ardia" /etc/apparmor.d/*; then
  echo "Ubuntu may stop Bloodia here, as it does not know this copy's sandbox. tools/install installs one that it knows" >&2
fi

# Crash dumps go with the profile, not to ~/.config.
export BREAKPAD_DUMP_LOCATION="$profile/Crash Reports"
# Without this the engine uses the folder of an installed Ardia.
export ARDIA_DATA_DIR="$profile"
set -- "--ozone-platform=$platform" "--user-data-dir=$profile/Chromium" --no-first-run $store
if [ "$platform" = wayland ]; then
  # Chromium's Wayland thread reads for both clients, including during Vulkan presentation.
  set -- --ardia-shared-wayland-display "$@"
fi
# The engine reads the profiles before it loads Bloodia. What is to change in them changes now.
"$here/prepare" "$profile"
[ -n "$fresh" ] || exec "$here/ardia" "$@"
status=0
"$here/ardia" "$@" || status=$?
exit "$status"
