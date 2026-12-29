<div align="center">
  <img src="docs/screenshots/banner.png" alt="AyraGram, a clean, modern Telegram app for your desktop">
  <br><br>
  <p>
    <a href="https://github.com/xevrane/AyraGram/releases/latest"><img src="https://img.shields.io/github/v/release/xevrane/AyraGram?label=release&color=8b6cf0" alt="Newest release"></a>
    <a href="https://github.com/xevrane/AyraGram/releases"><img src="https://img.shields.io/github/downloads/xevrane/AyraGram/total?color=8b6cf0" alt="Downloads"></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPLv3-8b6cf0" alt="Licence: GPLv3"></a>
    <img src="https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-8b6cf0" alt="Platform: Windows 10 and 11">
    <img src="https://img.shields.io/badge/C%2B%2B-20-8b6cf0" alt="C++ 20">
    <img src="https://img.shields.io/badge/Qt-6.12-8b6cf0" alt="Qt 6.12">
    <a href="https://github.com/xevrane/AyraGram/actions/workflows/checks.yml"><img src="https://github.com/xevrane/AyraGram/actions/workflows/checks.yml/badge.svg" alt="Checks"></a>
  </p>
  <p>
    <a href="#download">Download</a> ·
    <a href="#overview">Overview</a> ·
    <a href="#features">Features</a> ·
    <a href="#the-new-design">Design</a> ·
    <a href="#privacy-and-security">Privacy</a> ·
    <a href="#build-from-source">Build</a> ·
    <a href="#documentation">Docs</a> ·
    <a href="#contributing">Contributing</a>
  </p>
</div>

## Download

**[Download the newest version](https://github.com/xevrane/AyraGram/releases/latest)** for 64-bit Windows 10 or 11.

| File | Choose it if |
| --- | --- |
| `AyraGram-...-setup.exe` | You want to install it like a normal app |
| `AyraGram-...-portable.zip` | You want to run it from a folder without installing |

Windows may show **Windows protected your PC**, because the app is not signed by a company
that Windows knows. Check that you got the file from this page, then choose **More info** and
**Run anyway**. Each release lists SHA-256 checksums, so you can check your file.

AyraGram tells you when there is a new version and installs it when you agree. Versions up to
7.5.2 can't do this yet, so [update them by hand](docs/faq.md#does-it-update-itself) once.

## Overview

AyraGram is an unofficial, open source Telegram client for Windows. It uses your normal
Telegram account and Telegram's own servers, so your chats are the same as on your phone.

It takes the full Telegram Desktop app and changes three things:

- **Less to miss.** Quick jump, Catch me up, Waiting for you and Snooze help you keep up
  with busy chats.
- **A new look.** Nearly every screen is redesigned around one calm purple style, in dark
  and light.
- **More control.** Lock single chats, choose what others can see, filter messages and
  decide which buttons you want.

<details>
<summary><b>Table of contents</b></summary>

- [Download](#download)
- [Overview](#overview)
- [AyraGram and Telegram Desktop](#ayragram-and-telegram-desktop)
- [Features](#features)
  - [Quick jump](#quick-jump)
  - [Catch me up](#catch-me-up)
  - [Waiting for you](#waiting-for-you)
  - [Snooze](#snooze)
  - [Two chats side by side](#two-chats-side-by-side)
  - [Organised Saved Messages](#organised-saved-messages)
  - [Chat Lock](#chat-lock)
  - [Voice and music player](#voice-and-music-player)
  - [Voice messages to text](#voice-messages-to-text)
  - [Photo and video viewer](#photo-and-video-viewer)
  - [Calls](#calls)
  - [Group calls](#group-calls)
  - [Notifications](#notifications)
- [Windows and Android](#windows-and-android)
- [The new design](#the-new-design)
- [Speed and memory](#speed-and-memory)
- [More tools](#more-tools)
- [Keyboard shortcuts](#keyboard-shortcuts)
- [Privacy and security](#privacy-and-security)
- [Build from source](#build-from-source)
- [Project structure](#project-structure)
- [Documentation](#documentation)
- [Contributing](#contributing)
- [Questions](#questions)
- [Disclaimer](#disclaimer)
- [Licence and credits](#licence-and-credits)

</details>

## AyraGram and Telegram Desktop

| | Telegram Desktop | AyraGram |
| --- | :---: | :---: |
| Your Telegram chats, groups, channels, bots, folders and stickers | ✅ | ✅ |
| Voice, video and group calls | ✅ | ✅ |
| Jump to any chat, setting or action from one box | – | ✅ |
| Summary of what matters in a busy chat | – | ✅ |
| List of people you have not answered | – | ✅ |
| Hide a chat and let it come back later | – | ✅ |
| Two full chats in one window | – | ✅ |
| PIN for single chats | – | ✅ |
| Saved Messages sorted by type, with dates | – | ✅ |
| Ghost mode, for everything or for one chat | – | ✅ |
| Keep deleted and edited messages | – | ✅ |
| Hide messages by rule, or from one person | – | ✅ |
| Local Premium: the star beside your name, only on your screen | – | ✅ |
| No ads in channels | Premium | ✅ |
| Choice of translation services | – | ✅ |
| Hide the window from recordings | – | ✅ |
| Updates inside the app | ✅ | ✅ |
| Official support from Telegram | ✅ | – |

## Features

The people and messages in all pictures are made up.

### Quick jump

<img align="right" width="380" src="docs/screenshots/quick-jump.png" alt="Quick jump">

Press `Ctrl + Space` anywhere in the app and type a few letters.

- Find chats, contacts, groups and channels
- Open any setting without looking for its page
- Do things straight away: switch between dark and light, mute or lock the open chat,
  mark all chats as read, make a group
- Go to your saved links, photos, files and notes
- See your recent chats before you type
- Search the text in all your messages

Use the arrow keys and `Enter`. Press `Esc` to close it. Locked chats keep their names
hidden here.

<br clear="right">

### Catch me up

<img align="right" width="380" src="docs/screenshots/catch-me-up.png" alt="Catch me up">

A chat with 20 or more new messages gets a **Catch me up** button. It puts the important
things first:

- Replies to you and mentions
- Polls, and whether you voted
- The most liked messages
- Photos, videos, links and files
- Who wrote the most, and since when

Click anything to go to that message. Opening it does **not** mark the chat as read. It
looks at up to 500 new messages, and it does not use an AI service.

<br clear="right">

### Waiting for you

<img align="right" width="380" src="docs/screenshots/waiting-for-you.png" alt="Waiting for you">

People who wrote last and did not get an answer from you in the last 30 days.

- Answer from the list without opening the chat
- Choose **No reply needed** to take someone off the list
- Use **Mark all as read** to clear it
- Open it with **Waiting** next to your folders or in the side menu

It only shows private chats with people, not groups or bots.

<br clear="right">

### Snooze

Mute only stops the sound, and an archived chat is easy to forget. Snooze hides a chat
**and brings it back**.

- Right-click a chat and choose **Snooze**
- Pick tonight, in 3 hours, tomorrow, Monday or your own date and time
- The chat leaves your list, stays quiet, and returns to the top by itself
- Open **Snoozed** next to your folders to see these chats or bring one back now

A snoozed chat can only come back while AyraGram is open.

### Two chats side by side

![Two chats side by side](docs/screenshots/two-chats.png)

- Drag a chat from the list to the right side, or right-click it and choose
  **Open on the Side**
- Read and write in both
- Drag the line between them to change their size

It needs a wide window. Groups with topics cannot open on the side.

### Organised Saved Messages

![Organised Saved Messages](docs/screenshots/saved-messages.png)

Your normal Saved Messages chat stays the same, with one row of tabs on top:

- **Photos, Links, Files, Voice, Notes and Music**, each with a count
- Everything grouped by date, such as Today, This week or October
- One search for everything you saved
- Click an item to see it in the chat, then go back to where you were

### Chat Lock

<img align="right" width="300" src="docs/screenshots/chat-lock.png" alt="Chat Lock">

Put single chats behind a 4-digit PIN.

- Hides the name, photo and messages in the chat list, search, forwarding and
  notifications
- Locks again when you leave the chat, or after 5 minutes away from the computer
- Makes people wait after 5 wrong tries, up to one hour
- Asks for the PIN before a lock can be removed
- Change the PIN in **Settings > Privacy and Security > Chat Lock**

It works on this computer only and is not encryption. A call from a locked person still
shows their name.

<br clear="right">

### Voice and music player

![Player](docs/screenshots/player.png)

- A bar on top with the waveform. Drag it to go to any moment
- Keeps playing when you open another chat, and shows in the list where the sound is from
- A card with everything in the queue. The next voice message plays by itself
- Speeds of 1x, 1.25x, 1.5x and 2x, volume, and 5-second skips
- Repeat, shuffle and order for music, with cover pictures
- A dot on voice messages you have not heard

### Voice messages to text

Press the small **→A** button on a voice message, or **Show text** in the player.

By default this happens **on your computer** where your language is supported, using
Telegram's speech models. They download when they are needed. People with Telegram Premium
can choose cloud transcription instead.

### Photo and video viewer

- A soft, blurred background made from the photo itself
- One bar for save, forward, select text, draw and rotate
- Small previews for albums and a counter such as "Photo 3 of 5"
- **New:** slideshow, mirror and flip, repeat video, 10-second skips, frame by frame, and
  more keys. Press `F1` to see them all
- Opens without a white flash

### Calls

![Calls](docs/screenshots/calls.png)

- Cat ears around the photo, with a glow that follows the voice
- Slide to answer, or click Accept or Decline
- The microphone button fills up while you speak, so you know it can hear you
- Full-window video, with your own picture in a corner
- A small bar with mute and end call while you use other chats

### Group calls

![Group call](docs/screenshots/group-call.png)

- People float around the room, and the person who speaks moves to the middle
- Messages appear as speech bubbles over the person who wrote them
- One large video with smaller ones beside it
- A list of people that slides in, with an **Allow** button for raised hands
- New screens for scheduled calls and for listeners who are muted

### Notifications

<img align="right" width="300" src="docs/screenshots/notifications.png" alt="Notifications">

- Rounded cards with the photo, name, time and message
- **Reply** and **Mark as read** when you point at one
- **Hide all** when there are several
- They slide in and make room for each other
- Locked and snoozed chats stay private and quiet

<br clear="right">

## Windows and Android

AyraGram is also a [phone app](https://github.com/xevrane/AyraGram-Android).

| Feature | Windows | Android |
| --- | :---: | :---: |
| Ghost mode with timers and a rule for each chat | ✅ | ✅ |
| Chat Lock, a PIN for single chats | ✅ | ✅ |
| Quick jump, Catch me up, Waiting for you and Snooze | ✅ | ✅ |
| Keep deleted messages and earlier versions of edited ones | ✅ | ✅ |
| Message filters and shadow ban | ✅ | ✅ |
| Hide ads, stories and reactions | ✅ | ✅ |
| Quiet hours, Message Shot, message details and IDs | ✅ | ✅ |
| Hide the app from recordings | ✅ | ✅ |
| Backup of your settings, and updates inside the app | ✅ | ✅ |
| Local Premium | ✅ | – |
| Two chats side by side | ✅ | – |
| Organised Saved Messages | ✅ | – |
| New voice and music player, viewer and call screens | ✅ | – |
| Compact chat list, your own font and message width | ✅ | – |

## The new design

Purple is the default. There is a dark and a light version of everything, and a Telegram
blue theme for people who like the classic look.

![Telegram blue theme](docs/screenshots/blue-theme.png)

<details open>
<summary><b>Everything that was redesigned</b></summary>

| Part | What changed |
| --- | --- |
| **Login** | A centred card, a QR code with the cat logo, real flags for every country, a new code page and smooth steps between pages |
| **Chat list** | Rounded rows, larger photos, clearer names, short dates, purple media labels, and one line for groups with topics |
| **Search bar** | Darker field with a purple outline, and a pencil button for a new message |
| **Empty screen** | A cat that follows your mouse, blinks, sleeps and winks, with shortcuts to Search, Contacts and Saved Messages |
| **Chat** | Your messages on the right, rounder bubbles, a soft glow behind the chat, the photo in the top bar |
| **Message box** | A floating rounded box with a separate send and microphone button |
| **Message buttons** | A heart, Reply, Forward and more, right beside the message you point at |
| **Sending and deleting** | A sent text flies into its bubble, and a deleted message turns to dust |
| **Side menu** | Large photo with a glow, clear groups, quick switches and a cat at the bottom |
| **Settings** | The list on the left and the page on the right, in rounded cards, with search |
| **Profiles** | Large photo with a glow, round buttons, cards, a music banner and the user, group or channel ID |
| **Menus and pop-ups** | Rounder, cleaner and smoother |
| **Viewer, calls and notifications** | New screens, described above |

</details>

## Speed and memory

- Scrolling glides instead of jumping with each step of the mouse wheel
- One highlight follows your mouse through lists and menus
- Animations follow the refresh rate of your screen
- The photo viewer gives its memory back after you close it
- Unused memory goes back to Windows when nobody uses the app for a while
- A fault that filled the memory while the window was covered or the screen was off is fixed

### Memory compared with Telegram Desktop

In our test, AyraGram needed **about a third less memory** than the official app after a fresh
start: around 325 MB instead of around 490 MB.

| After a fresh start | Telegram Desktop 7.4.7 | AyraGram 7.5.3 |
| --- | ---: | ---: |
| First run | 494 MB | 326 MB |
| Second run | 582 MB | 325 MB |
| Third run | 470 MB | 320 MB |

Telegram Desktop had three accounts and AyraGram had two, and that explains part of the
difference. AyraGram needs more memory the longer you use it.

<details>
<summary><b>How this was measured</b></summary>

- Both apps ran at the same time on the same Windows 11 computer, with windows of the same size
- Both were logged in, and no chat was opened
- The numbers are the private memory of each app, 40 to 45 seconds after the start
- Telegram Desktop was the version from the Microsoft Store

</details>

### Before and after

Measured on one computer with a 180 Hz screen while AyraGram was being made:

| | Before | After |
| --- | ---: | ---: |
| Animation speed | about 120 per second | about 180 per second |
| Memory after closing the photo viewer | 711 MB | 473 MB |
| Memory after using many screens | 437–456 MB | 402–408 MB |

Your numbers will differ. They depend on your computer and chats.

## More tools

These tools come from the project AyraGram is based on, credited in [NOTICE.md](NOTICE.md).
Find them in **Settings > AyraGram Preferences**.

<details open>
<summary><b>Ghost mode</b></summary>

- Three easy modes: Off, Quiet and Full ghost, or your own mix
- Hide that you read, type, watch stories or are online
- A rule for every chat: always hidden, never hidden, or like the others
- A ghost button at the top of each chat
- A timer, for a while or every day
- A warning before a reply gives you away
- A list of chats you read secretly, with a button to send the read tick
- Send with a short delay, or without sound
- The same settings for all accounts, or separate ones

</details>

<details open>
<summary><b>Message history and filters</b></summary>

- Keep messages that others delete, and earlier versions of edited ones (off by default)
- Hide messages with your own rules, for all chats or only one
- Shadow ban a person: you do not see their messages, and they are not blocked
- Hide messages from people you blocked
- Import and export your filters

</details>

<details open>
<summary><b>Local Premium</b></summary>

- Shows the Premium star beside your name, **only on your own screen**
- Premium emoji you send look right to other people with AyraGram. In the normal Telegram app
  they are plain emoji
- Folder tags in the chat list
- It is free and off by default. Turn it on in **AyraGram Features**

Lists, tables, formulas and headings in the message editor are free too, also without Local
Premium. They are sent as neat normal text.

It is **not** Telegram Premium. Bigger limits, faster downloads and everything else that
Telegram's servers check still need the real one.

</details>

<details open>
<summary><b>Handy extras</b></summary>

- **A switch for every AyraGram feature**, so you keep only what you use
- **Quiet hours** without sounds and pop-ups
- **Backup** of your AyraGram settings in one file
- **Streamer mode** keeps the window out of recordings and screen sharing
- **Message Shot** turns selected messages into a picture, with a theme you choose
- **Translation** with Telegram, Google, Yandex, Microsoft or your system
- **Send confirmations** for stickers, GIFs, voice messages and round videos
- **Message details**: dates, views, file size, resolution, bitrate and more
- **IDs** of people, groups and channels, with one click to copy
- **Account age** as an estimate
- **Read up to here** for a single message
- **Repeat Message** sends a message again with one click
- **User Messages** finds everything one person wrote in a group
- **Unlimited recent stickers**, and a choice to show only the emoji and stickers you added
- **Clean names**: broken text that covers other lines is tidied up
- **Mini apps** in a bigger window, or opened as on Android
- **Reduce Network Activity** stops extra lookups, such as music covers from the internet
- **Quick admin shortcuts** in groups you manage
- **Better link previews** for some websites (off by default)
- **Fewer distractions**: hide ads, stories, reactions, similar channels or premium statuses.
  Ads are hidden by default

</details>

<details open>
<summary><b>Look settings</b></summary>

- Six styles of the app icon
- Background glow, animation speed and a compact chat list
- Avatar corners from square to circle
- Bubble roundness, bubble tails and message width
- See-through deleted messages, and simpler quotes and replies
- Your own monospace font
- Marks or icons for deleted and edited messages
- Seconds in message times
- Notification counters, the app icon badge and the All Chats tab
- Which items appear in the side menu, tray menu, message field and right-click menu

</details>

## Keyboard shortcuts

| Keys | What they do |
| --- | --- |
| `Ctrl + Space` | Quick jump |
| `Ctrl + Shift + G` | Full ghost on or off |
| `Ctrl + F` | Search |
| `Alt + Up` / `Alt + Down` | Previous / next chat |
| `Ctrl + Shift + Up` / `Ctrl + Shift + Down` | Previous / next folder |
| `Ctrl + 0` | Saved Messages |
| `Ctrl + J` | Contacts |
| `Ctrl + 9` | Archive |
| `Ctrl + L` | Lock the app, if you set a passcode |
| `F1` in the viewer | All viewer keys |

See [all shortcuts](docs/shortcuts.md), including those for photos and videos.

## Privacy and security

- AyraGram has **no server of its own**, no statistics and no crash reports that are sent
- Locks, snoozes and extra settings stay on your computer
- Voice messages are turned into text on your computer where possible
- Ghost mode and message history are off until you turn them on

| Please know | |
| --- | --- |
| Chat Lock is not encryption | It hides chats in the app, but not from someone who can copy your files |
| Saved deleted messages are not encrypted | They are in the `tdata` folder on your computer |
| Never share your `tdata` folder | Someone who has it may be able to use your account |
| Some features contact other services | For example Google, if you choose it as your translator |

[PRIVACY.md](PRIVACY.md) lists everything that is stored and every service that is contacted.
Found a security problem? Please report it privately, as described in
[SECURITY.md](SECURITY.md).

## Build from source

You only need this if you want to change the code. Otherwise, use the
[ready-made download](#download).

### What you need

| | |
| --- | --- |
| System | Windows 10 or 11, 64-bit |
| Compiler | Visual Studio 2026 with the 14.44 toolset, MFC, ATL and Windows SDK 10.0.26100 |
| Tools | Python 3.10 and Git |
| Free disk space | About 100 GB. The libraries alone take about 50 GB |
| Memory | 16 GB or more is a good idea |
| Telegram keys | Your own free [API credentials](docs/api_credentials.md) |

### Steps

1. Read the [Windows guide](docs/building-win.md). It lists the exact Visual Studio parts.
2. Make an empty folder with a short path, such as `D:\TBuild`, and open the Visual Studio
   terminal there as the guide describes.
3. Get the code and build the libraries. This takes hours, but only the first time.

   ```bat
   git clone --recursive https://github.com/xevrane/AyraGram.git tdesktop
   tdesktop\Telegram\build\prepare\win.bat
   ```

4. Set up the project with your own keys.

   ```bat
   cd tdesktop\Telegram
   configure.bat x64 -D TDESKTOP_API_ID=YOUR_API_ID -D TDESKTOP_API_HASH=YOUR_API_HASH
   ```

5. Build the app.

   ```bat
   cd ..
   cmake --build out --config Release --target Telegram
   ```

The finished app is `out\Release\AyraGram.exe`.

**Tip:** if the compiler runs out of memory, run `set _CL_=/MP4` first. For quicker test
builds, add `-D AYRA_FAST_LINK=ON` to step 4. More help is in
[Questions and answers](docs/faq.md).

There are guides for [Linux](docs/building-linux.md) and [macOS](docs/building-mac.md), but
AyraGram is only tested on Windows.

## Project structure

```text
AyraGram
├── Telegram
│   ├── SourceFiles
│   │   ├── ayra          AyraGram's own features and settings
│   │   ├── dialogs       chat list
│   │   ├── history       messages and the open chat
│   │   ├── calls         calls and group calls
│   │   ├── media         player and viewer
│   │   └── ...           the rest of the app
│   ├── Resources         icons, texts and themes
│   ├── lib_ui            shared interface parts
│   └── build             scripts for libraries and releases
├── cmake                 build settings
├── docs                  guides and pictures
└── tools                 checks for the code
```

AyraGram is written in C++20 with Qt 6.12 and built with CMake.
[How the code is organised](docs/architecture.md) shows which file belongs to which feature.

## Documentation

| For everyone | For developers |
| --- | --- |
| [All features](docs/features.md) | [Contributing](CONTRIBUTING.md) |
| [Keyboard shortcuts](docs/shortcuts.md) | [How the code is organised](docs/architecture.md) |
| [Questions and answers](docs/faq.md) | [Build on Windows](docs/building-win.md) |
| [Privacy](PRIVACY.md) | [API credentials](docs/api_credentials.md) |
| [Getting help](SUPPORT.md) | [Code style](REVIEW.md) |
| [Changelog](CHANGELOG.md) | [Security policy](SECURITY.md) |
| | [Maintaining and releasing](docs/maintaining.md) |

## Contributing

Bug reports, ideas and pull requests are welcome, also from beginners.

1. Look through the [open issues](https://github.com/xevrane/AyraGram/issues), or
   [open a new one](https://github.com/xevrane/AyraGram/issues/new/choose).
2. Read [CONTRIBUTING.md](CONTRIBUTING.md) before you change the code.
3. Run `python tools/check_repo.py`, then open a pull request.

Everyone here follows the [Code of Conduct](CODE_OF_CONDUCT.md).

## Questions

<details>
<summary><b>Is this made by Telegram?</b></summary>

No. AyraGram is an independent project that uses Telegram's public API.

</details>

<details>
<summary><b>Can my account be banned?</b></summary>

Nobody can promise that it is safe. Telegram allows other apps, but some features may go
against its rules. See the [disclaimer](#disclaimer).

</details>

<details>
<summary><b>Do locks and snoozes work on my phone?</b></summary>

No. They stay on the computer where you set them.

</details>

<details>
<summary><b>I forgot my Chat Lock PIN</b></summary>

Log out of that account in AyraGram and log in again. That removes its locks.

</details>

<details>
<summary><b>Does it update itself?</b></summary>

Yes, from version 7.5.3 on. It tells you about a new version, and installs it when you agree. Your
login and settings stay. Older versions need the newest setup file once.

</details>

More answers are in [docs/faq.md](docs/faq.md).

## Disclaimer

AyraGram is not made, endorsed or supported by Telegram. Some features, such as ghost mode,
keeping deleted messages and hiding ads, are not in the official apps and may go against
Telegram's [API terms](https://core.telegram.org/api/terms). You use them at your own risk.
The app comes without any warranty, as the licence explains.

## Licence and credits

AyraGram is free software under the [GNU GPL v3](LICENSE), with the OpenSSL exception in
[LEGAL](LEGAL). You may use, study, change and share it. If you share a changed version, you
must share its source code under the same licence.

It builds on the work of Telegram Desktop and other open source projects. They are all
credited in [NOTICE.md](NOTICE.md).

<div align="center">
  <br>
  <img src="Telegram/Resources/art/icon256.png" width="56" alt="AyraGram cat">
  <p><a href="#overview">Back to top</a></p>
</div>
