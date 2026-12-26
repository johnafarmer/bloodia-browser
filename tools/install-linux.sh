# The Linux half of tools/install. Everything goes into the person's own folders, but for the sandbox's permission file.
case "${XDG_DATA_HOME:-}" in /*) data="$XDG_DATA_HOME" ;; *) data="$HOME/.local/share" ;; esac
program="$(readlink -m "$HOME/.local/lib/bloodia")"
command="$HOME/.local/bin/bloodia"
entry="$data/applications/bloodia.desktop"
permission="/etc/apparmor.d/bloodia-$(id -u)"

not_open() {
  [ ! -e "$program/start.lock" ] || flock -n "$program/start.lock" true || { echo "Bloodia is open. Quit it first" >&2; exit 1; }
}

# Ubuntu 24.04 and later refuse programs the user namespaces that Chromium's sandbox is made of, unless a file of the
# system names the program. This one names Bloodia's engine and allows it that. It is for whatever lies at that path.
permit() {
  [ "$(cat /proc/sys/kernel/apparmor_restrict_unprivileged_userns 2>/dev/null || echo 0)" = 1 ] || return 0
  wanted="$(cat <<PROFILE
# Lets Bloodia's engine build its sandbox from user namespaces, and changes nothing else for it. Written by tools/install,
# removed by tools/install --remove.
abi <abi/4.0>,
include <tunables/global>

profile bloodia-$(id -u) "$program/ardia" flags=(unconfined) {
  userns,
}
PROFILE
)"
  if [ "$(cat "$permission" 2>/dev/null)" != "$wanted" ]; then
    cat <<SAY

Ubuntu blocks the sandbox that keeps web pages away from your files, unless the system knows the program. One small file has
to go into /etc/apparmor.d, which needs your password:

  $permission

It lets $program/ardia create user namespaces. Nothing else changes. That program lies in your own
folder, so anything that already runs as you could put another program in its place and get the same permission.

SAY
    if ! { printf '%s\n' "$wanted" | sudo tee "$permission" >/dev/null && sudo apparmor_parser -r "$permission"; }; then
      # Not left there unread, or the next run would take it for done.
      [ ! -e "$permission" ] || sudo rm -f "$permission"
      echo "The permission is missing, so Bloodia is installed and can not start yet. Run tools/install again to add it." >&2
      exit 1
    fi
  fi
}

install_it() {
  case "$program$data" in *[!A-Za-z0-9._/@+-]*)
    echo "Bloodia can not be installed below a folder with a space or a special character in its name: $program" >&2; exit 1 ;;
  esac
  not_open
  built="$(tools/linux-app --release)"
  mkdir -p "$(dirname "$program")" "$(dirname "$command")" "$(dirname "$entry")"
  rm -rf "$program.new" "$program.old"
  cp -R "$built" "$program.new"
  not_open
  [ ! -e "$program" ] || mv "$program" "$program.old"
  mv "$program.new" "$program"
  rm -rf "$program.old"

  ln -sfn "$program/bloodia" "$command"
  (cd icons/linux && find hicolor -type f) | while read -r icon; do
    mkdir -p "$data/icons/$(dirname "$icon")"
    cp "icons/linux/$icon" "$data/icons/$icon"
  done
  # Windows carry the name `bloodia`, by which a desktop finds this entry and its icon.
  cat > "$entry" <<ENTRY
[Desktop Entry]
Type=Application
Name=Bloodia
Comment=Browse the web
Exec=$program/bloodia
Icon=bloodia
Terminal=false
Categories=Network;WebBrowser;
StartupWMClass=bloodia
ENTRY
  permit
  echo "Bloodia is installed. Open it from the menu, or with $command"
}

uninstall() {
  not_open
  rm -rf "$program" "$program.new" "$program.old"
  [ "$(readlink "$command" 2>/dev/null)" != "$program/bloodia" ] || rm -f "$command"
  rm -f "$entry"
  (cd icons/linux && find hicolor -type f) | while read -r icon; do rm -f "$data/icons/$icon"; done
  if [ -e "$permission" ]; then
    echo "Removing $permission needs your password."
    sudo apparmor_parser -R "$permission" || true
    sudo rm -f "$permission"
  fi
  echo "Bloodia is removed. Your profile is still in $data/bloodia"
}
