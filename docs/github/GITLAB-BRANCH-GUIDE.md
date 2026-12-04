# Putting your branch on GitLab

*(This guide lives on GitHub only. It is not part of the GitLab project.)*

Our code lives on GitHub. The course grades the **GitLab** repo, and it wants
commits from **every member**, on **branches with meaningful names**. So the
work is split into six ready-made branches on GitHub. Each person copies
their branch into GitLab and commits it **as themselves**, and Rowan merges
it.

Every branch is already checked with the course's own Makefile: it builds,
its unit tests pass, and the style and static checks pass. You don't have to
change any code. Copy, commit, push.

GitLab project:
`git@gitlab.cs.uleth.ca:2026_03_cpsc2721_majorproject/mp_group_f/text-adventure-game.git`

---

## The order matters

The branches stack: each one builds on everything before it. **Do your branch
only after the one before it is merged into GitLab `main`.** If you go early,
your commit would also contain the previous person's files.

| # | Branch | Who | What it adds |
|---|---|---|---|
| 1 | `setup-core` | Rowan | Removes the Placebo class; game state, console input and output, scene pictures |
| 2 | `b3-items` | **Zeynep** | The `Item` and `Inventory` classes and the text helpers, with unit tests |
| 3 | `b1-movement` | Rowan | Rooms, the world, the player, `go`, `help`, `quit`, the typed game loop |
| 4 | `b2-environment` | Rowan | `look`, and the dark, locked, hazard and loop rooms; the full town |
| 5 | `b3-item-actions` | **Heather-May** | The `take`, `drop` and `inventory` commands, with unit tests |
| 6 | `exterior-3d` | Rowan | The first-person 3D town, interiors, textures and world files |

Rowan will message the group chat when it's your turn.

---

## One-time setup (do this once, any time before your turn)

You need **Git** and a terminal. On Windows, use **Git Bash** (comes with Git
for Windows) or WSL. On a Mac, use Terminal.

### 1. Tell Git who you are

Your commit is credited to whatever name and email Git has, so this is the
step that gets you the credit. Use the email of your **GitLab** account:

```bash
git config --global user.name "Your Name"
git config --global user.email "you@uleth.ca"
```

### 2. Give GitLab an SSH key

Skip this if you already push to gitlab.cs.uleth.ca from this computer.

```bash
ssh-keygen -t ed25519 -C "cpsc2720-gitlab"
```

Press Enter three times to accept the defaults. Then print the public key:

```bash
cat ~/.ssh/id_ed25519.pub
```

Copy the whole line it prints (it starts with `ssh-ed25519`). In GitLab:
**avatar (top left) → Preferences → SSH Keys → Add new key**, paste it, and
click **Add key**.

Check it works (type `yes` if it asks about the host):

```bash
ssh -T git@gitlab.cs.uleth.ca
```

It should say *Welcome to GitLab, @your-username!*

### 3. Clone the GitLab project

Pick a folder that is **not** inside the GitHub repo, then:

```bash
git clone git@gitlab.cs.uleth.ca:2026_03_cpsc2721_majorproject/mp_group_f/text-adventure-game.git
```

---

## Your turn: copy your branch into GitLab

Replace `BRANCH` with your branch name from the table (`b3-items` for
Zeynep, `b3-item-actions` for Heather-May). Run these one at a time:

```bash
cd text-adventure-game
git checkout main
git pull
git checkout -b BRANCH
git fetch https://github.com/rowanfeland/CPSC2720-TextBasedASCII.git BRANCH
git restore --source=FETCH_HEAD --staged --worktree .
git status
```

`git status` should list **only your files** as new or changed:

- **Zeynep (`b3-items`):** `include/Item.hpp`, `include/Inventory.hpp`,
  `include/TextUtil.hpp`, `src/Item.cpp`, `src/Inventory.cpp`,
  `src/TextUtil.cpp`, `test/testInventory.cpp`, `test/testTextUtil.cpp`
- **Heather-May (`b3-item-actions`):** `include/ItemCommands.hpp`,
  `src/ItemCommands.cpp`, `test/testItemCommands.cpp`, plus small updates to
  `src/CommandRegistry.cpp` (registering the commands) and
  `test/testGame.cpp`

If you see a lot more files than that, the branch before yours isn't merged
yet. Stop, and run `git checkout main` then `git branch -D BRANCH` to start
over later.

If it looks right, commit and push:

```bash
git commit -m "Add the Item and Inventory classes with unit tests"
git push -u origin BRANCH
```

Use a message that describes your branch:

| Branch | Commit message |
|---|---|
| `b3-items` | `Add the Item and Inventory classes with unit tests` |
| `b3-item-actions` | `Add the take, drop and inventory commands with unit tests` |

The push prints a link to **create a merge request**. Open it, set the target
to `main`, and click **Create merge request**. That's it: tell Rowan, and he
merges it.

---

## Optional: build and test it yourself

Only if you have the tools installed (WSL or Linux with g++, GoogleTest,
cppcheck and cpplint). From inside `text-adventure-game`:

```bash
make test_game && ./test_game    # unit tests
make play_game && ./play_game    # the game (use a big terminal)
make style                        # style check
make static                       # static analysis
```

GitLab also runs all of these on every push: the **Pipelines** page shows a
green tick when they pass.

---

## For Rowan: merging, and the Moodle submission

**Your own branches** (`setup-core`, `b1-movement`, `b2-environment`,
`exterior-3d`) use the same steps above, from your own GitLab clone.

**Merging.** On each merge request, wait for the pipeline. Then click
**Merge**, and leave "Delete source branch" **unticked**: the branches are the
evidence of how work was divided.

**Before submitting:**

1. In GitLab, go to **Manage → Members → Invite members**. Add `ahmed` and
   `marker2721` with the role **Reporter**.
2. Check the latest pipeline on `main` is green.
3. Get the commit identifier: open **Code → Commits** on `main`, click the
   top commit, and copy its full ID (40 characters). Or from a clone:

   ```bash
   git checkout main && git pull && git log -1 --format=%H
   ```

4. On Moodle, submit the project URL
   `https://gitlab.cs.uleth.ca/2026_03_cpsc2721_majorproject/mp_group_f/text-adventure-game`
   and that commit ID.

**Two things to watch on the first pipelines:**

- **`staticAnalysis`:** our machines run a newer cppcheck, which prints
  "Limiting analysis of branches" notes on the 3D code and counts them as a
  failure. The course runner's cppcheck is probably older and won't print
  them, but check the `staticAnalysis` job once `exterior-3d` is pushed. The
  `versionInfo` job shows which version it used. If it fails only on those
  notes, the fix is splitting a few long functions.
- **`coverage`:** on our machines, lcov 2.0 with GCC 15 stops on a
  GoogleTest "mismatched end line" message. The course image uses GCC 13.3,
  which doesn't do that. Coverage itself is 95% of lines.

---

## If something goes wrong

| Problem | Fix |
|---|---|
| `Permission denied (publickey)` | Your SSH key isn't added to GitLab, or you're using a different key. Redo setup step 2. |
| `fatal: couldn't find remote ref` | Check the branch name spelling; it's case-sensitive. |
| `git status` shows a lot of files | The previous branch isn't merged yet. See above. |
| Commit shows the wrong name | Fix setup step 1, then `git commit --amend --reset-author --no-edit` and `git push --force-with-lease`. |
| Anything else | Message Rowan. Don't merge anything yourself. |
