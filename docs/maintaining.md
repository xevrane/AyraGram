# Maintaining AyraGram

How changes reach `main`, and how a new version is released.

## How `main` is protected

Nobody pushes straight to `main`, including the owner. Every change needs a pull request that:

- passes the **repository** check
- is up to date with `main`
- has no open review comments
- is merged with **Squash and merge**, so that each change is one commit

`main` cannot be deleted or force-pushed. Release tags such as `v7.5.1` cannot be moved or
deleted.

The rules are in [`.github/rulesets`](../.github/rulesets). GitHub does not read these files by
itself. After you change one, update the rule in **Settings > Rulesets** too.

An approval is not required yet, because the project has one maintainer and GitHub does not let
people approve their own pull requests. Once there is a second maintainer, set the required
approvals to 1.

## Review a pull request

1. Check that it does one thing and that the description is clear.
2. Read every changed file. Look closely at `.github`, `cmake`, `tools`, `Telegram/build` and
   submodule changes, because they can run code on other computers.
3. Build it and try it, if it changes the app.
4. Add a label. Labels sort the release notes.
5. Merge it with **Squash and merge**.

## Release a new version

1. Update the version and [CHANGELOG.md](../CHANGELOG.md) in a pull request, and merge it.
2. [Build](building-win.md) that exact commit of `main`.
3. Make the setup file with [Inno Setup](https://jrsoftware.org/isinfo.php) 6:

   ```bat
   ISCC.exe /DMyAppVersion=7.5.4 /DMyAppVersionFull=7.5.4 /DMyBuildTarget=win64 ^
     /DReleasePath=D:\TBuild\tdesktop\out\Release ^
     /DMyOutputBaseFilename=AyraGram-7.5.4-windows-x64-setup ^
     /OD:\TBuild\release Telegram\build\setup.iss
   ```

4. Make the portable zip with the script below. It adds a signed list of the files, because the
   updater in the app uses this zip and only accepts this signature. The script never packs the
   `tdata` folder, which holds your login.

   ```bash
   python tools/make_update.py out/Release path/to/release --key path/to/private-key.pem
   ```
5. Install, open, update and remove the setup version. Open the portable version from an empty
   folder. Both must show the login page.
6. Create a release with a new tag such as `v7.5.4`. Add both files and their SHA-256 checksums.
   Don't rename the zip, and don't mark the release as a pre-release. Otherwise the app does not
   find it.
7. Download both files again and compare the checksums.
8. Update the last release from inside the app, once installed with setup and once portable.

**Keep a safe, private copy of the update key.** Without it, the apps people have can't update to a
new version. Its public half is `kPublicKey` in `Telegram/SourceFiles/ayra/ui/ayra_updater.cpp`.

To try an update before the release, set the environment variable `AYRA_UPDATE_TEST` to a server on
the same computer, such as `http://127.0.0.1:8765/`. It must answer `latest` like GitHub does. The
signature is still checked.
