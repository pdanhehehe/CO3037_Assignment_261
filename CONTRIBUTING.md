# Contributing

The course grades each member on their own work, so the commit history must show who did what: **commit your own part yourself**, in small commits.

## 1. One-time git setup

Use the email of your GitHub account, otherwise GitHub does not link the commits to you:

```powershell
git config --global user.name "<your GitHub username>"
git config --global user.email "<email of your GitHub account>"
git clone https://github.com/pdanhehehe/CO3037_Assignment_261.git
```

## 2. Branches

- `main` is always buildable. Nobody pushes to it directly; changes arrive through pull requests.
- One branch per task: `<type>/<scope>-<short-description>`, e.g. `feat/node-hub-espnow-rx`, `docs/protocol-mqtt-topics`.
- Start from an up-to-date `main`:
  ```powershell
  git switch main; git pull
  git switch -c feat/node-hub-espnow-rx
  ```

## 3. Commit messages

[Conventional Commits](https://www.conventionalcommits.org), **one short line**:

```
<type>(<scope>): <summary>
```

- Types: `feat` `fix` `docs` `chore` `test` `refactor`
- Scopes: `node-garden` `node-ble` `node-hub` `firmware-common` `tasmota` `gateway` `ai` `web` `assistant` `coreiot` `tools` `docs`
- Examples: `feat(node-hub): receive ESP-NOW packets` · `fix(gateway): anchor RPC method filters` · `docs(tasmota): add relay board wiring`

## 4. Issues

- One issue per task, with **one assignee** and the label of its technology element (`T06`, `T08`, …, `N01`).
- Use the **Task** template: goal, done when, element, evidence.

## 5. Pull requests

- Link the issue (`Closes #<number>`) and fill in the template: what changed, how it was tested, evidence.
- **Another member reviews** before merging.
- Firmware must build (`pio run`) and Python services must start before you open the PR.

## 6. Secrets

Never commit Wi-Fi passwords, CoreIOT access tokens, broker passwords, API keys or bot tokens.

- Every secret file has a committed example twin; the real file is in `.gitignore`:

  | Committed example | Real file (ignored) |
  |---|---|
  | `firmware/<node>/include/config.example.h` | `firmware/<node>/include/config.h` |
  | `gateway/.env.example` | `gateway/.env` |
  | `gateway/tb-gateway/config/tb_gateway.example.json` | `gateway/tb-gateway/config/tb_gateway.json` |

- Run `git status` before every commit and check that no real config file is listed.
- Exports from CoreIOT must not contain tokens; the Discord webhook URL (it contains a token) is kept in a CoreIOT server attribute, never in the export.
- **If a secret was committed:** regenerate it at once (new CoreIOT token, new Wi-Fi password, new bot token) and tell the team. Removing it from the history is not enough – it is already public on GitHub.

## 7. Firmware versions

- Each firmware project defines `FW_TITLE` and `FW_VERSION` in `include/version.h`, with [semantic versioning](https://semver.org) (`MAJOR.MINOR.PATCH`).
- Raise `FW_VERSION` for every firmware uploaded to CoreIOT for OTA, and tag the commit it was built from: `node-hub-vX.Y.Z`.
  ```powershell
  git tag node-hub-v1.1.0; git push origin node-hub-v1.1.0
  ```

## 8. Evidence

A technology element earns points only with evidence. As soon as something works, save a screenshot, log or short video in `docs/evidence/` named `<ID>_<short-description>_<yyyymmdd>.<ext>`, e.g. `T06_espnow-rx-log_20261115.png`. Prefixes: `T01`–`T15`, `N01`–`N07`, `S1`–`S5` (smoke tests), `M` (measurements). Details in [docs/README.md](docs/README.md).

## 9. AI tools

AI tools may assist with code and the report. The project declares this once, in the section "Use of AI tools" of the root [README.md](README.md) and in the report appendix; no per-use log is kept. Review everything an AI tool produces for your part: you must be able to explain it in the oral exam.
