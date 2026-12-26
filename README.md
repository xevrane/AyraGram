<div align="center">
  <img src="Telegram/Resources/art/icon256.png" width="112" alt="AyraGram logo">
  <h1>AyraGram</h1>
  <p>A clean, modern Telegram app for your desktop.</p>
  <p>
    <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPLv3-8b6cf0" alt="Licence: GPLv3"></a>
    <img src="https://img.shields.io/badge/platform-Windows-8b6cf0" alt="Platform: Windows">
    <a href="https://github.com/Ansh-Vortex/AyraGram/actions/workflows/checks.yml"><img src="https://github.com/Ansh-Vortex/AyraGram/actions/workflows/checks.yml/badge.svg" alt="Checks"></a>
  </p>
</div>

![Voice message player](docs/screenshots/player.png)

AyraGram is an unofficial Telegram client written in C++ and Qt. It uses your
normal Telegram account and Telegram's own servers.

## Features

**Find and follow your chats**
- **Quick jump:** press `Ctrl + Space` to reach any chat, setting or action.
- **Waiting for you:** a list of people who wrote last and have no answer yet.
- **Catch me up:** replies, mentions and popular messages from a busy group first.
- **Snooze:** hide a chat and let it come back later by itself.
- **Two chats side by side** in one window.

**Media and calls**
- A player for music and voice messages, with a queue and speed control.
- Voice messages turned into text.
- Redesigned calls, group calls and photo viewer.
- Saved Messages sorted into photos, links, files, voice and notes.

**Privacy**
- **Chat Lock:** put single chats behind a PIN.
- **Ghost mode:** choose what others see, such as read and online status.
- **Message history:** keep deleted and edited messages on your own computer.
- **Filters:** hide messages that match your rules.

**Look**
- Purple by default, in dark and light, with a Telegram blue theme as an option.

## Screenshots

The people and messages in these pictures are made up.

| Two chats side by side | Waiting for you |
| --- | --- |
| ![Two chats](docs/screenshots/two-chats.png) | ![Waiting for you](docs/screenshots/waiting-for-you.png) |
| **Calls** | **Telegram blue theme** |
| ![Calls](docs/screenshots/calls.png) | ![Blue theme](docs/screenshots/blue-theme.png) |

## Build it

There is no ready-made download yet, so you build AyraGram from source.

You need Windows 10 or 11 (64-bit), Visual Studio, Python 3.10, Git, a lot of free
disk space, and your own Telegram [API credentials](docs/api_credentials.md).
The first build takes hours because it also builds Qt and the other libraries.

```bat
git clone --recursive https://github.com/Ansh-Vortex/AyraGram.git tdesktop
tdesktop\Telegram\build\prepare\win.bat
cd tdesktop\Telegram
configure.bat x64 -D TDESKTOP_API_ID=YOUR_API_ID -D TDESKTOP_API_HASH=YOUR_API_HASH
```

Read the full [Windows guide](docs/building-win.md) first. It lists the exact
Visual Studio parts and the terminal to use. Guides for [Linux](docs/building-linux.md)
and [macOS](docs/building-mac.md) are included, but AyraGram is only tested on Windows.

## Where things are

| Folder | What is in it |
| --- | --- |
| `Telegram/SourceFiles/ayra` | Most AyraGram features and settings |
| `Telegram/SourceFiles` | The rest of the app |
| `Telegram/Resources` | Icons, texts and themes |
| `Telegram/lib_ui` | Buttons, menus and other interface parts |
| `docs` | Build guides and pictures |

## Help out

Bug reports, ideas and pull requests are welcome. Start with
[CONTRIBUTING.md](CONTRIBUTING.md) and follow the [Code of Conduct](CODE_OF_CONDUCT.md).
Found a security problem? Please report it privately, as described in
[SECURITY.md](SECURITY.md).

## Good to know

AyraGram is not made or endorsed by Telegram. Some features, such as ghost mode
and keeping deleted messages, are not in the official apps and may go against
Telegram's [API terms](https://core.telegram.org/api/terms). Use them at your own risk.

## Licence

AyraGram is free software under the [GNU GPL v3](LICENSE), with the OpenSSL
exception in [LEGAL](LEGAL). It is built on the work of other projects, credited
in [NOTICE.md](NOTICE.md).
