# Changing Blood's `ui`

`pkg/` is Blood's source at the pinned commit with `patches/blood-ui/*.patch` applied in order. Edit it in place, then:

```sh
git --git-dir=.deps/blood-src.git diff -- pkg > patches/blood-ui/NNNN-what-it-does.patch
rm -rf pkg && tools/get-blood
```

A new file is left out until `git --git-dir=.deps/blood-src.git add -Nf <file>` names it. `diff` shows only edits no patch
holds yet. To rework an existing patch, move it and every later one out of the folder,
run `rm -rf pkg && tools/get-blood`, apply it with `git --git-dir=.deps/blood-src.git apply`, edit, and save it again.
`0001-*` holds shared and Linux changes, `0002-*` macOS ones. Keep each as small as it can be.
