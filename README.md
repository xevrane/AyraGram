<div align="center">
  <img src="Telegram/Resources/art/icon256.png" width="112" alt="AyraGram logo">
  <h1>AyraGram</h1>
  <p>A clean, modern Telegram app for your desktop.</p>
  <p>
    <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPLv3-8b6cf0" alt="Licence: GPLv3"></a>
    <img src="https://img.shields.io/badge/platform-Windows-8b6cf0" alt="Platform: Windows">
    <a href="https://github.com/Ansh-Vortex/AyraGram/actions/workflows/checks.yml"><img src="https://github.com/Ansh-Vortex/AyraGram/actions/workflows/checks.yml/badge.svg" alt="Checks"></a>
  </p>
  <p>
    <a href="#features">Features</a> ·
    <a href="#screenshots">Screenshots</a> ·
    <a href="#build-it">Build it</a> ·
    <a href="#guides">Guides</a> ·
    <a href="CONTRIBUTING.md">Contribute</a>
  </p>
</div>

![Voice message player](docs/screenshots/player.png)

AyraGram is an unofficial Telegram client written in C++ and Qt. It uses your
normal Telegram account and Telegram's own servers, so your chats are the same as
on your phone.

## Features

This is the short list. [docs/features.md](docs/features.md) explains each one and
where to find it.

### New in AyraGram

**Keep up with your chats**

| Feature | What it does |
| --- | --- |
| **Quick jump** | Press `Ctrl + Space` and type to reach any chat, setting or action |
| **Catch me up** | With 20 or more new messages, shows replies to you, polls, the most liked messages, photos, links and files first |
| **Waiting for you** | Lists people who wrote last and have no answer yet, with a reply box and Mark all as read |
| **Snooze** | Hides a chat until tonight, tomorrow, Monday or a time you pick |
| **Two chats side by side** | Drag a chat to the side, or right-click it and choose Open on the Side |
| **Organised Saved Messages** | Sorts what you saved into photos, links, files, voice, notes and music, with one search for all of it |

**Privacy**

| Feature | What it does |
| --- | --- |
| **Chat Lock** | Hides the name, photo and messages of single chats behind a 4-digit PIN |

**Voice, music and calls**

| Feature | What it does |
| --- | --- |
| **New player** | Waveform, queue, speed, volume and 5-second skips for voice messages and music |
| **Voice to text in the player** | Shows the text of a voice message while you listen |
| **New call screens** | Redesigned calls, video calls and group calls that react to who is speaking |

**Look and feel**

| Feature | What it does |
| --- | --- |
| **Purple design** | Redesigned login, chat list, chats, menus, profile, settings, notifications and photo viewer, in dark and light |
| **Telegram blue theme** | An extra theme if you like the classic colours |
| **Buttons beside messages** | Reply, react and more when you point at a message |
| **Smooth and light** | Smoother scrolling and animations, and unused memory is given back when the app is idle |

### Also included

AyraGram also keeps the extra tools of the project it is based on, credited in
[NOTICE.md](NOTICE.md):

- **Ghost mode:** choose whether to send read, story, online and typing status.
- **Message history:** save deleted messages and earlier versions of edited ones.
- **Message filters:** hide messages with your own rules, or shadow ban a person.
- **Streamer mode:** keep the app window out of screen recordings and sharing.
- **Message Shot:** turn selected messages into a neat picture.
- **Translation:** Telegram, Google, Yandex, Microsoft or your system.
- **Details:** user and chat IDs, message details and approximate account age.
- **No ads**, and send confirmations for stickers, GIFs, voice and round videos.
- **Many look settings:** avatar corners, bubble radius, message width, fonts, and
  which buttons and menu items to show.

You also get the usual Telegram Desktop features, such as folders, topics, stickers,
bots and several accounts.

## Screenshots

These are made-up people and messages.

| Quick jump | Catch me up |
| --- | --- |
| ![Quick jump](docs/screenshots/quick-jump.png) | ![Catch me up](docs/screenshots/catch-me-up.png) |
| **Two chats side by side** | **Waiting for you** |
| ![Two chats](docs/screenshots/two-chats.png) | ![Waiting for you](docs/screenshots/waiting-for-you.png) |
| **Saved Messages** | **Chat Lock** |
| ![Saved Messages](docs/screenshots/saved-messages.png) | ![Chat Lock](docs/screenshots/chat-lock.png) |
| **Calls** | **Group calls** |
| ![Calls](docs/screenshots/calls.png) | ![Group call](docs/screenshots/group-call.png) |
| **Notifications** | **Telegram blue theme** |
| ![Notifications](docs/screenshots/notifications.png) | ![Blue theme](docs/screenshots/blue-theme.png) |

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

## Guides

| Page | What it is for |
| --- | --- |
| [Features](docs/features.md) | Every feature and where to find it |
| [Keyboard shortcuts](docs/shortcuts.md) | The keys you can use |
| [Questions and answers](docs/faq.md) | Common questions and problems |
| [Privacy](PRIVACY.md) | What is stored and which services are contacted |
| [Security](SECURITY.md) | How to report a security problem |
| [How the code is organised](docs/architecture.md) | Where to start in the code |
| [Contributing](CONTRIBUTING.md) | How to report bugs and send changes |
| [Changelog](CHANGELOG.md) | What changed |
| [Getting help](SUPPORT.md) | Where to ask |

## Help out

Bug reports, ideas and pull requests are welcome. Start with
[CONTRIBUTING.md](CONTRIBUTING.md) and follow the [Code of Conduct](CODE_OF_CONDUCT.md).

## Good to know

AyraGram is not made or endorsed by Telegram. Some features, such as ghost mode,
keeping deleted messages and hiding ads, are not in the official apps and may go
against Telegram's [API terms](https://core.telegram.org/api/terms). Use them at your
own risk.

## Licence

AyraGram is free software under the [GNU GPL v3](LICENSE), with the OpenSSL
exception in [LEGAL](LEGAL). It is built on the work of other projects, credited
in [NOTICE.md](NOTICE.md).
