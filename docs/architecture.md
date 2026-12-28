# How the code is organised

AyraGram is based on Telegram Desktop, a C++ app that uses Qt. It is one program, built
with CMake. This page shows where to start.

## Folders

| Folder | What is in it |
| --- | --- |
| `Telegram/SourceFiles/ayra` | Most AyraGram features and settings |
| `Telegram/SourceFiles/dialogs` | The chat list |
| `Telegram/SourceFiles/history` | Messages and the open chat |
| `Telegram/SourceFiles/calls` | Calls and group calls |
| `Telegram/SourceFiles/media` | Player, photo and video viewer |
| `Telegram/SourceFiles/settings` | The normal settings pages |
| `Telegram/SourceFiles/window` | Main window, side menu, notifications, themes |
| `Telegram/SourceFiles/data` | Chats, people, messages and files in memory |
| `Telegram/SourceFiles/api`, `mtproto` | Talking to Telegram's servers |
| `Telegram/Resources` | Icons, texts, themes and animations |
| `Telegram/lib_ui` | Shared interface parts, such as buttons, menus and boxes |
| `Telegram/codegen` | Tools that turn style and text files into C++ |
| `cmake` | Build settings |

## AyraGram's own files

These are in `Telegram/SourceFiles/ayra`.

| Files | Feature |
| --- | --- |
| `ayra_settings` | All extra settings, saved in `tdata/ayra_settings.json` |
| `data/ayra_database` | Saved deleted and edited messages |
| `ayra_features` | Switches of our own features, saved in `tdata/ayra_features.json` |
| `ui/ayra_ghost` | Ghost mode: rules for chats, modes, timers and warnings |
| `ui/ayra_backup` | Saves and loads the settings file |
| `ui/ayra_icon_picker` | The app icon chooser |
| `ui/ayra_quick_jump` | Quick jump |
| `ui/ayra_catch_up` | Catch me up |
| `ui/ayra_updater` | Updates from GitHub |
| `ui/ayra_later` | Snooze and Waiting for you |
| `ui/ayra_saved` | Organised Saved Messages |
| `ui/ayra_list` | The list that quick jump, catch up and Saved Messages share |
| `ui/ayra_chat_lock` | Chat Lock |
| `ui/ayra_side_drop` | Dropping a chat to open it on the side |
| `ui/ayra_player` | Parts of the player |
| `ui/ayra_call` | The look of calls and group calls |
| `ui/ayra_message_actions` | Buttons beside a message |
| `ui/ayra_notify` | The look of notifications |
| `ui/ayra_tint` | Purple light and theme colours |
| `ui/ayra_memory` | Gives unused memory back |
| `features/filters` | Message filters |
| `features/translator` | Translation services |
| `features/message_shot` | Message Shot |
| `features/streamer_mode` | Streamer mode |
| `ui/settings` | AyraGram Preferences pages |

## Styles and texts

- **Sizes, fonts and icons** are in `.style` files. The build turns them into C++, and the
  code uses them as `st::name`.
- **Colours** are in `Telegram/lib_ui/ui/colors.palette`. Themes change them, so use
  a palette colour, not a fixed one.
- **Texts** are in `Telegram/Resources/langs/lang.strings`. The code uses them as
  `tr::name`. AyraGram's own names start with `ayra_`.

Some newer AyraGram texts are still written directly in the code. Moving them to
`lang.strings` is a good first contribution.

## Good to know

- Interface code runs on the main thread. Move slow work away with `crl::async`.
- A new file only becomes part of the app after you add it to `Telegram/CMakeLists.txt`.
- Any place that shows a chat's name, photo or text must respect Chat Lock. Check
  `Ayra::ChatLock::Hidden(peer)`.
- [AGENTS.md](../AGENTS.md) and [REVIEW.md](../REVIEW.md) have more detailed coding rules.
