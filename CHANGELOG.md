# Changelog

This file lists what changed in AyraGram. Changes in the Telegram Desktop version it is
based on are in [changelog.txt](changelog.txt).

## 7.5.4 (December 2026)

### Added

- An animated crystal cat beside the name of the owner of AyraGram. It goes by the account ID, so
  nobody can copy it with a name or a photo
- Lists, tables, formulas, headings and hidden sections in messages without Premium. Telegram keeps
  the rich form for Premium accounts, so AyraGram sends them as neat normal text
- Folder tags in the chat list with **Local Telegram Premium**
- The crystal cat is also in replies, the side menu, Settings and the chat preview

### Changed

- Your text now flies from the field into its bubble in wide windows too, and new messages slide in
  more softly
- Downloads and uploads ask for more at once, which helps on fast connections
- Chats you left long ago no longer stay ready in memory, and unused memory goes back to Windows
  again and again while the app is in the background
- **AyraGram Preferences** in Settings has the cat logo instead of a star
- The **Message** button on a profile looks like the buttons beside it
- **Local Telegram Premium** no longer raises limits that Telegram checks itself, such as the
  length of a message or the size of a file. Those messages failed before
- **Open Telegram links with AyraGram** replaces "Register URL Scheme", and opens the Windows page
  where you choose the app

### Fixed

- A crash after leaving a chat while the mouse was on the buttons beside a message
- Square corners over the message preview in Chat Settings
- Settings pages that stopped in a straight line above the bottom of the window
- A darker square behind the round corners of windows and boxes
- Square corners on lists inside cards, such as the devices in Active sessions
- Small nicks in the top corners of boxes such as **Send as a file**
- **Active sessions** said "Loading" for up to a minute after the start of the app
- The **Block user** row and the search row in Settings, which were out of line with the cards

## 7.5.3 (December 2026)

### Added

- Updates inside the app, for the setup and the portable version. AyraGram tells you about a new
  version, downloads it when you agree, checks its signature and restarts
- **Updates** in AyraGram Preferences, to check by hand or turn the automatic check off

## 7.5.2 (26 December 2026)

Based on Telegram Desktop 7.5.1.

### Added

- Ghost Mode has its own page, with a short explanation under every switch
- Three easy ghost modes (Off, Quiet, Full ghost) and your own mix
- Ghost rules for single chats: always hidden, never hidden, or the same as other chats
- A ghost button at the top of a chat
- A ghost timer, for a while or every day
- A warning before a reply shows that you read the chat or are online
- "Read but not told": the chats you read secretly, with a button to send the read tick
- `Ctrl + Shift + G` turns full ghost on or off
- AyraGram Features: turn each of our features on or off
- Six styles of the app icon
- Background glow, animation speed and a compact chat list
- Quiet hours without notifications
- Save your AyraGram settings to a file and load them on another computer
- About AyraGram

### Changed

- A lock button replaces the hidden Shift-click in the ghost settings
- Saving deleted and edited messages, Local Premium and Disable Ads are now in
  **AyraGram Features**

## 7.5.1, the first public version (26 December 2026)

Based on Telegram Desktop 7.5.1.

### Added

- Quick jump with `Ctrl + Space`
- Catch me up for chats with many new messages
- Waiting for you, with replies and Mark all as read
- Snooze for chats
- Two chats side by side
- Organised Saved Messages with one search
- Chat Lock with a PIN
- A new player for voice messages and music, with the text of voice messages
- Slideshow, mirror, flip and repeat in the viewer, and a page with all its keys
- Slide to answer, voice glow and a small bar for calls
- Speech bubbles, a moving stage and an Allow button in group calls
- A heart, Reply and Forward beside messages
- Country flags on the login page
- A Telegram blue theme

### Changed

- New name, logo and purple design, in dark and light
- Redesigned login, chat list, chats, menus, profile, settings, notifications, calls,
  group calls and photo viewer
- Voice messages are turned into text on your computer by default
- Smoother scrolling and animations that follow your screen's refresh rate
- Lower memory use, also after you close the photo viewer
- Saving deleted and edited messages is off until you turn it on
- Account age is now estimated on your computer, without asking a bot

### Fixed

- Memory filled up while the window was covered or the screen was off
- A white flash when a photo was opened for the first time

### Removed

- Donation pages and links
- Badges, language files and crash reports that used outside servers
- The choice of other app icons
- The automatic updater
