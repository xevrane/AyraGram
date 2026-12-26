# Questions and answers

### Is AyraGram made by Telegram?

No. It is an independent project that uses Telegram's public API and servers.

### Can my account be banned for using it?

Nobody can promise that it is safe. Telegram allows other apps, but features such as ghost
mode, keeping deleted messages and hiding ads may go against its
[API terms](https://core.telegram.org/api/terms). They are your choice and your risk.

### Where can I download it?

There is no ready-made download yet. Follow the
[Windows build guide](building-win.md). Do not trust copies from other websites.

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

No. Get the newest code with `git pull` and
`git submodule update --init --recursive`, then build again.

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
