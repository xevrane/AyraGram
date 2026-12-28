# Questions and answers

### Is AyraGram made by Telegram?

No. It is an independent project that uses Telegram's public API and servers.

### Can my account be banned for using it?

Nobody can promise that it is safe. Telegram allows other apps, but features such as ghost
mode, keeping deleted messages and hiding ads may go against its
[API terms](https://core.telegram.org/api/terms). They are your choice and your risk.

### Where can I download it?

Only from the [releases page](https://github.com/xevrane/AyraGram/releases/latest).
Do not trust copies from other websites. You can also
[build it yourself](building-win.md).

### Why does Windows warn me?

The app is not signed by a company that Windows knows. If you got it from the releases page,
choose **More info** and **Run anyway**.

### Does it work on Linux or macOS?

The code has build guides for both, but AyraGram is only tested on Windows.
On those systems things may be broken.

### Will my locks, snoozes and settings appear on my phone?

No. They are stored on the computer where you set them.

### I forgot my Chat Lock PIN

Log out of that account in AyraGram and log in again. That removes its locks. Have your
phone ready, because you need a new login code.

### Why does "Show text" stop working for voice messages?

AyraGram normally does this on your computer, and needs to download a speech model for your
language first. Not every language has one. Then Telegram's servers may do it, with limits
for accounts without Premium, so try again later.

### Why is an account's age only approximate?

Telegram does not always share it. AyraGram then makes a rough guess from the user ID,
which can be wrong by months.

### Why do I see a message that says plugins are not supported?

Plugins made for other apps do not work in AyraGram.

### Does it update itself?

Yes, from version 7.5.3 on, for the setup and the portable version. When there is a new version,
a window and a button below the chats tell you. AyraGram downloads it when you agree, checks its
signature and restarts. Your login and settings stay.

You can look for updates yourself, or turn the automatic check off, in
**Settings > AyraGram Preferences > Updates**.

Version 7.5.2 and older can't do this. To update them, or if an update does not work, close
AyraGram fully first, also in the tray, then:

- **Installed with setup:** run the newest setup file. Your login stays.
- **Portable:** replace the files from the newest zip and keep your `tdata` folder. It holds
  your login.
- **Built yourself:** run `git pull` and `git submodule update --init --recursive`, then build
  again.

### How do I remove it?

Use **Installed apps** in Windows settings. This also deletes the login and local data of
that copy. For the portable version, delete its folder.

### Can I use official Telegram Desktop as well?

Yes. They keep their data in separate folders. Telegram shows them as two separate devices.

### The build says that API_ID or API_HASH is missing

You need your own. See [API credentials](api_credentials.md).

### The compiler runs out of memory

It starts one job for each processor thread. In the same terminal, limit it before you
build:

```bat
set _CL_=/MP4
```

### The build fails with "PDB API call failed" or in libvpx

See [Troubleshooting](building-win.md#troubleshooting).
