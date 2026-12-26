# API credentials

Every build of AyraGram needs its own Telegram `api_id` and `api_hash`.

1. Sign in at [my.telegram.org](https://my.telegram.org) with your phone number.
2. Open **API development tools** and create an application.
3. Copy the `api_id` and `api_hash` it shows.
4. Pass them to the configure step as `TDESKTOP_API_ID` and `TDESKTOP_API_HASH`.

Keep the `api_hash` private. Do not commit it, paste it in an issue or show it in
a screenshot. `.env` files are already ignored by Git.

Do not use the keys of Telegram's official apps. Telegram's
[API terms](https://core.telegram.org/api/terms) ask every app to use its own.
