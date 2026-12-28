# Privacy

AyraGram has no server of its own. It does not collect statistics, and it does not send
crash reports. It asks GitHub for new versions, and you can turn that off.

This page describes AyraGram as built from this repository. Telegram has its own
[privacy policy](https://telegram.org/privacy) for your account and messages.

## What is stored on your computer

AyraGram keeps its data in the `tdata` folder.

| Data | File | Protection |
| --- | --- | --- |
| Your login and Telegram cache | several files | Encrypted; set a passcode in Settings for real protection |
| AyraGram settings | `ayra_settings.json` | Not encrypted |
| Saved deleted and edited messages, if turned on | `ayradata.db` | Not encrypted |
| Feature switches and quiet hours | `ayra_features.json` | Not encrypted |
| Ghost rules for chats, timers, and chats you read without telling | `ayra_ghost.json` | IDs and times only, no messages. Not encrypted |
| When AyraGram last looked for an update | `ayra_update.json` | Times only. Not encrypted |
| Which chats are locked, and your PIN | `ayra_chat_lock.json` | The PIN is stored as a salted hash; the list of chats is not encrypted |

**Never share your `tdata` folder.** Someone who has it may be able to use your account.

## What goes to other services

Voice messages are turned into text on your computer where your language is supported.
Otherwise, or if you choose cloud transcription with Telegram Premium, Telegram does it.

Your messages, calls and files go through Telegram, as in any Telegram app. AyraGram only
contacts these other services for these features:

| Service | When | What it gets | How to avoid it |
| --- | --- | --- | --- |
| Google, Yandex or Microsoft | You choose it as Translation Provider and translate | The text to translate | Keep Telegram as the provider, which is the default |
| Apple iTunes search | A song on a profile has no cover | The artist and song name | Turn on Reduce Network Activity |
| GitHub | A few times a day while the app is open, and when you update | A question for the newest version | Turn off **Check by itself** under **Updates**, or turn on Reduce Network Activity |
| dpaste.com | You publish or import filters with a link | The filters, which anyone with the link can read | Use the clipboard instead |

These services also see your internet address, like any website you visit.

If you turn on **Improve Link Previews**, some links you send, such as X or TikTok links,
are changed to other websites. The people who open them visit those websites. It is off
by default.

Links, bots and mini apps you open can contact their own websites.

## Other people's privacy

Saving deleted messages keeps things that others wanted to remove. Please be considerate,
and follow the laws where you live.

## Remove your data

To delete what is on this computer, log out in the app, close it and delete the `tdata`
folder. To delete your Telegram account, use Telegram's own
[account page](https://my.telegram.org/auth?to=delete).
