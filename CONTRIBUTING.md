# Contributing to AyraGram

Thank you for helping. You do not need to write code: clear bug reports and ideas
are useful too.

## Report a bug

1. Search the [open issues](https://github.com/Ansh-Vortex/AyraGram/issues) first.
2. Open a bug report and fill in the form.
3. Hide names, phone numbers and private messages in screenshots.

Security problems go to [SECURITY.md](SECURITY.md), not to a public issue.

## Suggest a feature

Open a feature request and say what problem it solves. For a large change, wait
for an answer before you start, so your work is not wasted.

## Change the code

1. Fork the repository and follow the [Windows build guide](docs/building-win.md).
2. Create a branch from `main`, for example `fix-player-queue`.
3. Make one change per pull request.
4. Run the repository check:

   ```
   python tools/check_repo.py
   ```

5. Build the app and try your change in dark and light mode.
6. Open a pull request and say what changed and how you tested it. Add before and
   after pictures if it changes how something looks.

The automatic check on GitHub does not build the app, because a full build takes
hours. Please say in the pull request if you could not build it.

### What happens next

- `main` is protected, so every change needs a pull request, also from the maintainer.
- The **repository** check must pass, and your branch must be up to date with `main`.
- A maintainer reads your change and may ask questions. Answer and resolve every comment.
- Your pull request is merged as one commit, so its title should say what it does.

[Maintaining AyraGram](docs/maintaining.md) explains the rules in full.

### Style

- Match the code around your change. [REVIEW.md](REVIEW.md) has the detailed rules.
- Put new AyraGram features in `Telegram/SourceFiles/ayra` where you can.
- Put texts people see in `Telegram/Resources/langs/lang.strings`, not in the code.
- Add new `.cpp` and `.h` files to `Telegram/CMakeLists.txt`.
- Use theme colours and the values in `.style` files, not fixed numbers.
- Keep the copyright notices at the top of existing files.

### Commit messages

Say what the commit does in one short line, such as `Fix the player queue order`.

### Code written with AI

You may use AI tools. Read and test the result yourself, and say in the pull
request that you used them.

## Never commit

- your `api_id`, `api_hash` or `.env` file
- your `tdata` folder, logs or login codes
- pictures of real chats

If you commit a secret by mistake, change it at once. Deleting the file does not
remove it from Git's history.

## Licence

Your contribution is published under the [GNU GPL v3](LICENSE) with the OpenSSL
exception in [LEGAL](LEGAL), like the rest of the project.
