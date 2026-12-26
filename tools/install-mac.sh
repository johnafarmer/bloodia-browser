# The Mac half of tools/install.
is_ours() { [ "$(plutil -extract CFBundleIdentifier raw "$1/Contents/Info.plist" 2>/dev/null)" = bloodia.browser ]; }
team_of() { codesign -dv "$1" 2>&1 | sed -n 's/^TeamIdentifier=//p' | grep -v '^not set$' || true; }

# An installed one is updated where it is.
app=/Applications/Bloodia.app
if ! is_ours "$app" && { is_ours "$HOME/Applications/Bloodia.app" || [ ! -w /Applications ]; }; then
  app="$HOME/Applications/Bloodia.app"
fi
if [ -e "$app" ] && ! is_ours "$app"; then echo "$app is another app" >&2; exit 1; fi

not_open() {
  if ps -axo comm= | grep -qxF "$app/Contents/MacOS/Bloodia"; then echo "Bloodia is open. Quit it first" >&2; exit 1; fi
}
# Out of the applications folder before it is deleted: macOS guards the inside of the apps that lie there.
take_out() {
  [ -e "$app" ] || return 0
  rm -rf build/old
  mkdir -p build/old
  mv "$app" build/old/
}

install_it() {
  not_open
  # The key to a profile's cookies is bound to who signed the app.
  if [ "$identity" = - ] && [ -n "$(team_of "$app")" ]; then
    echo "$app is signed by a developer. Without the same --sign IDENTITY it would lose the key to its profile" >&2
    exit 1
  fi
  built="$(tools/mac-app --release --sign "$identity")"
  not_open
  take_out
  mkdir -p "$(dirname "$app")"
  mv "$built" "$app"
  rm -rf build/old
  echo "Bloodia is installed: $app"
  if [ "$identity" = - ] && [ -e "$HOME/Library/Application Support/Bloodia/Chromium/Local State" ]; then
    echo "macOS may ask once for your login password, so that this build can read your profile's key. Choose Always Allow."
  fi
}

uninstall() {
  not_open
  take_out
  rm -rf build/old
  echo "Bloodia is removed. Your profile is still in $HOME/Library/Application Support/Bloodia"
}
