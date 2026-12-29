# Features

Most extra settings are in **Settings > AyraGram Preferences**.

- [New in AyraGram](#new-in-ayragram)
- [Ghost mode](#ghost-mode)
- [Message history](#message-history)
- [Message filters](#message-filters)
- [Other tools](#other-tools)
- [Look settings](#look-settings)

## New in AyraGram

### Quick jump

Press `Ctrl + Space` anywhere in the app and start typing. It finds chats, settings
and actions, such as switching to dark mode, muting the open chat or making a group.
Before you type, it shows your recent chats. Use the arrow keys and `Enter`, or `Esc`
to close it.

### Catch me up

A bar appears at the top of a chat with 20 or more new messages. Press **Catch me up**
to see the important parts first:

- replies to you and mentions
- polls, and whether you voted
- the most liked messages
- photos, links and files

It looks at up to 500 new messages. Opening it does not mark anything as read. The
messages are sorted on your computer, without an AI service.

### Waiting for you

A list of people who wrote last and did not get an answer in the last 30 days. You can
reply from the list, choose **No reply needed**, or use **Mark all as read**. Open it
with **Waiting** next to your folders or in the side menu. It only covers private chats
with people, not groups or bots.

### Snooze

Right-click a chat and choose **Snooze**. Pick tonight, in 3 hours, tomorrow, Monday or
your own time. The chat leaves your list and comes back to the top by itself. To see or
bring back snoozed chats, open **Snoozed** next to your folders or in the side menu. It
is there while you have snoozed chats. Unpin a pinned chat first.

Snoozes and the waiting list are kept on this computer only.

### Two chats side by side

Drag a chat from the list to the side of the window, or right-click it and choose
**Open on the Side**. Both chats work fully, and you can drag the line between them.

### Organised Saved Messages

Saved Messages has tabs for photos, links, files, voice, notes and music, sorted by
date. The search looks through everything you saved. The normal chat is still there as
the first tab.

### Chat Lock

Right-click a chat and choose **Lock Chat**, then choose a 4-digit PIN. One PIN opens all
your locked chats.

- A locked chat shows as "Locked chat" in the list, in search and in notifications.
- It hides again when you leave it, or after 5 minutes without using the computer.
- Five wrong tries start a waiting time, which grows up to one hour.
- Removing a lock asks for the PIN.
- Forgot the PIN? Log out of the account and log in again. That removes its locks.

Chat Lock works on this computer only, and it is **not encryption**. See
[Known limits](../SECURITY.md#known-limits).

### Player

The player for voice messages and music shows a waveform and the queue. You can change
the speed (1x, 1.25x, 1.5x, 2x) and the volume, and skip 5 seconds. Music can repeat or
play in a different order.

### Voice messages to text

Press **→A** on a voice message or **Show text** in the player. By default this happens on
your computer where your language is supported. The speech models come from Telegram and
download when they are needed. With Telegram Premium you can choose cloud transcription
instead. Where your computer cannot do it, Telegram's servers may, with their own limits.

### Photo and video viewer

The background is a soft blur of the photo. Save, forward, select text, draw and rotate are
in one bar. You can also start a slideshow, mirror or flip a photo, repeat a video, skip 10
seconds and move one frame at a time. Press `F1` to see every key.

### Calls and group calls

Calls, video calls and group calls have a new look. The shape around a photo follows the
voice of the person who speaks. A small bar keeps the call in reach while you chat.

### Messages

Point at a message to see a heart, Reply, Forward and a button for everything else. The heart
does not show where reactions are turned off. A sent text flies into its bubble, and a
deleted message falls apart into dust.

### Notifications

Pop-ups are rounded cards. Point at one to reply or mark it as read. **Hide all** closes
them together.

### Look

The login, chat list, chats, side menu, profile, settings, notifications and photo viewer
are redesigned. The default is purple, in dark and light. A Telegram blue theme is in
**Settings > Chat Settings**.

### Speed and memory

Scrolling, menus and page changes are smoother. When you have not used the app for a
while, it gives unused memory back to Windows.

### Settings of your own

- **AyraGram Features** turns quick jump, Catch me up, Waiting for you, Snooze, the buttons
  beside messages, slide to answer and the cat on or off.
- **Quiet hours** stop sounds and pop-ups between two times you choose. Calls still ring.
- **Appearance** has six app icons, the strength of the background glow, the speed of
  animations and a compact chat list.
- **Other > Backup** saves your AyraGram settings to a file and loads them on another
  computer. The file has no messages, accounts or PIN. It can have the IDs of chats with
  their own ghost rules, so keep it to yourself.
- **Updates** on the first page of AyraGram Preferences looks for new versions. When there is one, a
  button below the chats shows it too. Nothing is installed without your OK.
- **About AyraGram** shows the version, what is new and the keyboard shortcuts.

## Ghost mode

**AyraGram Preferences > Ghost Mode.** Press `Ctrl + Shift + G` to turn full ghost on or
off, or use the side menu or the tray icon.

| Mode | What it hides |
| --- | --- |
| Off | Nothing |
| Quiet | That you read messages and that you are typing |
| Full ghost | Reading, typing, stories and being online |
| My own mix | What you choose with the switches |

- **One chat.** Right-click a chat and choose **Ghost Mode** to always or never hide there.
  The small ghost at the top of a chat is purple when you are hidden. Click it to switch.
- **Timer.** Full ghost for an hour, four hours, until tomorrow or a time you pick, or every
  day at set hours. Your earlier choice comes back afterwards.
- **Warning.** Before you reply in ghost mode, the app tells you if the reply would show that
  you read the chat or are online.
- **Read but not told.** A list of the chats you read secretly. Click one to send the read
  tick. It has people and groups of up to 100 members, and keeps 200 chats for 30 days.
- **Locks.** The small lock keeps a switch as it is when ghost mode turns on or off.
- **When you send.** Send the read tick when you reply, send about 12 seconds later so you
  do not appear online, or send without sound.
- **Stories.** An optional reminder before you open a story.
- The same settings for all accounts, or separate ones for each.

What it cannot do:

- Reading a chat on your phone or in another app still sends the read tick.
- Being online is the same for everyone, so it cannot be hidden from only one person.
- The timer works while AyraGram is running.

## Message history

**AyraGram Preferences > AyraGram Features.** Off by default.

- **Save Deleted Messages** keeps messages that somebody deletes after you got them.
- **Save Edits History** keeps earlier versions. Right-click a message and choose
  **History**.

They are stored on your computer and are not encrypted. The app cannot bring back
messages that were deleted before you turned this on.

## Message filters

**AyraGram Preferences > Filters.** Off by default.

- Hide messages that match a rule, written as a regular expression
- Use a rule in every chat or only in one, and exclude chats
- Shadow ban: hide a person's messages without blocking them
- Hide messages from people you blocked
- Import and export filters through the clipboard, or a link on dpaste.com

## Other tools

- **Streamer mode** keeps the AyraGram window out of screen recordings and sharing.
- **Message Shot** makes a picture of the messages you select, with a theme you choose.
- **Translation Provider** lets you choose Telegram, Google, Yandex, Microsoft or your
  system.
- **Send confirmations** ask before you send a sticker, GIF, voice message or round video.
- **Message details** show the date, views, file size, bitrate and more.
- **IDs** of people and chats can be shown and copied.
- **Account age** is a rough estimate, unless Telegram gives the real month.
- **Disable Ads** hides sponsored messages. It is on by default.
- **Disable Stories** and **Hide Reactions** for channels, groups or private chats.
- **Read Message** marks a chat as read only up to the message you choose.
- **Improve Link Previews** changes some links you send to sites with better previews.
- **Filter Zalgo** cleans up names and texts that break the layout.
- **Local Telegram Premium** shows the star beside your name, only on your side. Premium emoji
  you send look right to other people with AyraGram, and are plain emoji in the normal app. It
  also shows folder tags in the chat list. It
  does not unlock limits, faster downloads or anything else that Telegram's servers check.
- **Rich text without Premium**: lists, tables, formulas, headings and hidden sections in the
  message editor are free. Without Premium they are sent as neat normal text, because Telegram
  keeps the rich form for Premium accounts. Photos and files inside a text still need Premium.
- **Repeat Message** sends a message again, and **User Messages** finds what one person wrote
  in a group. Both are in the right-click menu.
- **Unlimited Recent Stickers**, and **Show Only Added Emojis & Stickers**.
- **Reduce Network Activity** stops extra lookups, such as missing music covers and the
  automatic check for updates.
- **Mini apps** can open in a bigger window, or as on Android.

## Look settings

**AyraGram Preferences > Appearance** and **Chats.**

- Avatar corners from square to circle, and message bubble radius
- Wider messages for large monitors, and no message tail
- Your own monospace font
- Icons or text for deleted and edited messages
- Seconds in message times
- Hide the All Chats tab, notification counters or the badge on the app icon
- Choose what appears in the side menu, tray menu, message field and right-click menu
