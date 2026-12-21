# ZGit | Offline Version Control & Audit System

ZGit records the history of a Windows project on the same computer as its files. Engineers can review changes, save named versions, compare revisions, and restore a previous version while preserving history. ZGit runs from the command line without a server, internet connection, Git installation, account, or database.

**Start here** — [Install](#install-on-windows) · [Try a sample project](#quick-start) · [Command reference](#command-reference) · [JSON](#json-and-automation) · [Recovery](#zgit-recover) · [Troubleshooting](#troubleshooting)

> Keep a separate backup of the entire project, including `.ivcs`. Local history shares the project's disk. Test restoration on disposable data before using ZGit with production files. Stop any software that writes to the project before restoring or recovering it.

## Install on Windows

Use 64-bit Windows with the Universal C Runtime and a writable local project directory. The supplied executable is x86-64. Windows 7 and 8 compatibility has not been verified. Examples use PowerShell. Keep the program folder outside the projects you track.

### Option A — Use the compiled application

Obtain these four files together from the build machine or an approved internal distribution. The current build uses MSYS2 UCRT64. Use matching DLLs from the same toolchain.

```text
ZGit/
  zgit.exe
  libgcc_s_seh-1.dll
  libstdc++-6.dll
  libwinpthread-1.dll
```

**For the person preparing the offline package**, run the following in the source folder containing `zgit.exe`. Adjust the toolchain path if necessary. This creates a new package folder in your home directory.

```powershell
$package = Join-Path $HOME 'ZGit-package'
New-Item -ItemType Directory -Path $package -ErrorAction Stop
Copy-Item -LiteralPath .\zgit.exe -Destination $package
foreach ($dll in 'libgcc_s_seh-1.dll','libstdc++-6.dll','libwinpthread-1.dll') {
    Copy-Item -LiteralPath (Join-Path 'C:\msys64\ucrt64\bin' $dll) -Destination $package
}
& "$package\zgit.exe" help
```

**On the destination PC**, copy the complete package to a trusted location such as `C:\Tools\ZGit`. No compiler or Python installation is needed there. Verify the executable directly.

```powershell
& 'C:\Tools\ZGit\zgit.exe' help
```

To use `zgit` from any project, add the program folder to the current PowerShell session.

```powershell
$env:Path = "C:\Tools\ZGit;$env:Path"
Get-Command zgit
zgit help
```

For permanent access, open **Edit environment variables for your account**, select **Path → Edit → New**, enter `C:\Tools\ZGit`, save, and open a new terminal. If policy prevents editing Path, use the full executable path with the PowerShell call operator `&` as above. When running directly from the program folder, use `.\zgit.exe help`.

### Option B — Build from source

Developers need the complete source directory and a C++17 compiler with Windows headers. The development build uses MSYS2 UCRT64 G++. If preparing a connected build machine, install [MSYS2](https://www.msys2.org/) and run the following in its UCRT64 terminal. Deployment can remain offline.

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc
```

In PowerShell, change to the source directory and compile all translation units together. Replace the example source path with yours.

```powershell
Set-Location 'E:\zgit'
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
g++ --version
g++ -std=c++17 -Wall -Wextra *.cpp -o zgit.exe
if ($LASTEXITCODE -ne 0) { throw 'ZGit build failed' }
.\zgit.exe help
```

Use Option A to package this build. Compiling only the active file in an editor will omit required modules. The CLI entry point is `zgit.exe`.

## Quick start

Open PowerShell after setting up Path. This example creates a new temporary project. Run each command in order. Enter your name each time ZGit requests it.

```powershell
$demo = Join-Path $env:TEMP ("ZGit-demo-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $demo
Set-Location $demo
zgit init
Set-Content -Path .\machine.ini -Value 'speed=100' -Encoding ascii
zgit status
zgit add machine.ini
zgit commit -m "Initial machine configuration"
Set-Content -Path .\machine.ini -Value 'speed=150' -Encoding ascii
zgit diff
zgit diff-lines machine.ini
zgit add machine.ini
zgit commit -m "Increase speed to 150"
zgit log
zgit show 2
zgit diff 1 2
zgit check
```

You should see two commits. The line comparison shows `- speed=100` and `+ speed=150`. The historical comparison lists `machine.ini` as modified. The final check should report two commits and two objects.

**Optional restore exercise in the demo only.** Enter your name and answer `y` when prompted.

```powershell
zgit restore 1
Get-Content .\machine.ini
zgit log
zgit status
```

The file should contain `speed=100`. Commit 3 should be named `Restored commit #1`. Commit 2 remains available.

## How ZGit works

- The **working directory** contains the files you edit.
- The **index** records the paths and hashes selected by `add`. A deletion is recorded as `DELETED`. Staging does not preserve a separate copy of your edits.
- A **commit** records a numbered snapshot, message, author, and local timestamp. **HEAD** means the highest committed ID.
- A **snapshot** maps file paths to SHA-256 hashes. An **object** stores the full bytes for one hash. Identical content can share one object across files and commits.

ZGit searches upward from the current directory for the nearest `.ivcs` directory. Run commands from the project root to avoid ambiguity. Relative paths passed to `add` and `diff-lines` are resolved from that root, even inside a subdirectory. Quote paths and messages containing spaces. Replace placeholders such as `<id>` with real values.

## Command reference

| Command | Purpose | Input requested |
| --- | --- | --- |
| `zgit help` | List available commands | None |
| `zgit init` | Initialize the current folder | Name |
| `zgit status` | Inspect staged, unstaged, and untracked files | None |
| `zgit add <file>` | Stage a file or tracked deletion | Name |
| `zgit add .` | Stage the whole project | Name |
| `zgit commit -m "<message>"` | Save staged changes | Name |
| `zgit log` | List history, newest first | None |
| `zgit show <id>` | List a snapshot's files and hashes | None |
| `zgit diff` | Compare HEAD with the working directory | None |
| `zgit diff <old> <new>` | Compare two saved snapshots | None |
| `zgit diff-lines <file>` | Compare a text file with HEAD | None |
| `zgit check` | Validate repository records and objects | None |
| `zgit restore <id>` | Restore a snapshot as a new commit | Name and confirmation |
| `zgit recover` | Resolve an interrupted operation | Name and confirmation |

Append `--json` as the last argument to any command for structured output. Command names are lowercase. Use positive decimal commit IDs such as `1` and `12`.

### zgit help

```powershell
zgit help
```

Prints the built-in command list. Works outside a repository and is a useful installation check.

### zgit init

```powershell
Set-Location 'D:\Projects\MachineControl'
zgit init
```

Run once in an existing project folder. Enter your name to create `.ivcs` and record initialization in the audit log. Existing project files remain untracked until staged. An existing `.ivcs` in the current folder prevents reinitialization. Avoid creating nested repositories.

### zgit status

```powershell
zgit status
```

Reviews three groups of files.

| Group | Meaning | Typical action |
| --- | --- | --- |
| Staged | New, changed, or deleted paths selected for the next commit | Review before committing |
| Unstaged | Working files differ from the index or HEAD | Review and stage the intended version |
| Untracked | Files outside the current snapshot and index | Stage individually if needed |

A file edited after staging can appear in two groups. An unchanged file staged by `add .` may occupy the index without appearing as a change.

### zgit add

```powershell
zgit add "Source\Motor Controller.cpp"
zgit add "Config\obsolete.ini"
zgit add .
```

Each line is a separate example. Supply one file per call. If a tracked file has already been deleted on disk, passing its previous path stages the deletion. A missing untracked path is rejected. Arbitrary directory arguments are unsupported.

**Review before using `add .`.** It scans the entire project recursively, skips `.ivcs` directories, and stages tracked deletions. It can include executables, build products, credentials, backups, and unchanged files. There are no configurable ignore rules or built-in unstage command. Use individual paths for selective commits.

### zgit commit

```powershell
zgit commit -m "Update motor limits for line 2"
```

Requires a nonempty staging index and a single-line message. Your entered name becomes the author. ZGit verifies staged files, stores their contents, applies staged additions and deletions to the previous snapshot, and clears the index on success. Unstaged paths keep their previous committed versions.

If a staged file changes, inspect it and stage it again before committing. An index containing only unchanged entries can create a duplicate snapshot. Check status before staging.

### zgit log

```powershell
zgit log
```

Lists commit IDs, messages, authors, and timestamps in descending ID order. Find IDs here before running `show`, `diff`, or `restore`.

### zgit show

```powershell
zgit show 2
```

Displays the commit ID, file count, paths, and SHA-256 hashes for the full snapshot. Use `log` for author and message details. This command leaves working files unchanged.

### zgit diff

```powershell
zgit diff
zgit diff 1 2
```

With no IDs, compares the latest commit with files on disk, including new files and both staged and unstaged edits. With two IDs, compares the first snapshot to the second independently of current edits. Reversing the IDs reverses additions and deletions. Results are file-level `ADDED`, `MODIFIED`, and `DELETED` entries. A rename appears as a deletion and an addition.

### zgit diff-lines

```powershell
zgit diff-lines "Source\Motor Controller.cpp"
```

Shows removed lines with `-` and added lines with `+`. The file must exist both in HEAD and on disk. Use this for text files. Large comparisons can require substantial memory. This command accepts a single path and cannot compare two historical IDs.

### zgit check

```powershell
zgit check
```

Checks history numbering, metadata structure, snapshot availability, recorded snapshot checksums, referenced blobs, and stored object hashes. The staging index is also parsed. Success reports commit and object counts. It can take time on large histories.

A successful check does not establish that working files are clean, that backups are usable, or that authors are authenticated. Use `status` for working changes. If a check fails, preserve the project and error message before attempting recovery. The command does not repair corrupt data.

### zgit restore

```powershell
zgit status
zgit check
zgit log
zgit diff 5 2
zgit restore 2
```

This example assumes HEAD is 5. Review what would change from 5 to 2. Preserve unfinished work first. Restore requires an empty index, unchanged tracked files, valid snapshots and objects, and no untracked files blocking target paths.

Enter your name and type `y` or `Y` to confirm. Any other answer cancels. ZGit prepares the selected files, backs up current tracked files, replaces working files, removes tracked paths absent from the target, and verifies restored contents. Unrelated untracked files stay outside the new snapshot.

Success creates commit 6 with message `Restored commit #2`. Earlier commits remain available. To return to the former state, review changes and restore commit 5. This creates another commit. If interrupted, follow the recovery procedure below.

### zgit recover

```powershell
zgit recover
zgit check
zgit status
zgit log
```

Use only when ZGit reports an interrupted operation. First stop other writers and copy the complete project, including all temporary and backup directories, to separate storage. Enter your name and confirm recovery with `y`. Run the remaining checks after recovery succeeds.

- For an interrupted commit, ZGit validates a published commit and clears its index, or moves an unpublished snapshot aside.
- For an unfinished restore, it attempts to return affected files to the original commit. If the restore commit was published, it verifies the restored state before cleanup.
- Recovery can stop on unexpected edits, damaged history, or an unmarked backup. Preserve the files and request manual review. Never delete recovery markers or backup directories to bypass this warning.

Recovery is designed for specific interrupted operations. Disk failure, abrupt power loss, and all possible interruption points have not been exhaustively tested.

## JSON and automation

Place `--json` last. The CLI emits one JSON object. Check both the process exit code and `success`. Normal success returns 0 and reported failures generally return 1. Inspect `error` and `output` for details.

```powershell
$result = zgit check --json | ConvertFrom-Json
if ($LASTEXITCODE -ne 0 -or !$result.success) { throw $result.error }
$result.commits
$result.objects
(zgit log --json | ConvertFrom-Json).items
```

Example response for a new repository with no commits follows.

```json
{"success":true,"command":"check","commits":0,"objects":0,"output":"Integrity OK: 0 commits, 0 objects\n","error":"","items":[]}
```

| Command | Additional response data |
| --- | --- |
| `status` | Each item has a `staged`, `unstaged`, or `untracked` string |
| `log` | Items contain `commit_id`, `message`, `author`, and `timestamp` |
| `show` | Items contain `path` and `hash` |
| `diff` | Items contain `path` and `type` |
| `diff-lines` | Items contain `line`, `type`, and `content` |
| `check` | Top-level `commits` and `objects` counts |
| Successful commit or restore | Top-level commit ID, message, author, and timestamp |

**Interactive input still applies.** JSON mode buffers prompts until the command finishes. Supply the operator's name on standard input, followed by a separate confirmation line for restore or recovery. Collect explicit consent before sending confirmation. There is no `--user` option.

```powershell
$name = Read-Host 'Enter your name'
$name | zgit add machine.ini --json | ConvertFrom-Json
```

## Audit records and storage

Use a consistent name for each modifying operation. Blank names and names containing `|` are rejected. Timestamps come from the local computer. From the repository root, inspect recent audit events with PowerShell.

```powershell
Get-Content -LiteralPath .\.ivcs\audit.log -Tail 20
Select-String -LiteralPath .\.ivcs\audit.log -Pattern 'Action: RESTORE'
```

Audit entries record the declared user, time, operation, details, and outcome. Early validation errors and interrupted processes may leave no entry. Names are self-reported and the log is editable by users with filesystem access. Protect the folder with appropriate Windows permissions.

| Location under `.ivcs` | Contents |
| --- | --- |
| `index.txt` | Staged paths with hashes or deletion markers |
| `audit.log` | Operation records |
| `commits/commit_<id>.meta` | ID, message, author, timestamp, and for new commits a snapshot checksum |
| `snapshots/snapshot_<id>.meta` | New snapshot records |
| `commits/commit_<id>.snapshot` | Supported legacy snapshot format |
| `objects/<first two hash characters>/<remaining hash>` | Stored file contents |
| `operation.lock` | Temporary exclusive lock during repository commands |
| `commit.pending`, `restore.pending` | Interrupted-operation records |
| `restore_temp/`, `restore_backup/` | Prepared files and restore backups |

Files and directories appear as needed. Leave these internals under ZGit's control. Older executables may be unable to read newer snapshots.

## Backup and deployment limits

1. Stop all ZGit commands and project writers. Run `zgit check` and review `zgit status`.
2. Copy the entire project and its hidden metadata to separate storage. Keep independent backups even when integrity checks pass.
3. Preserve the original absolute project path, including the drive letter, when recovering a backup. Current snapshots and staging records store absolute paths. Moving a repository can cause validation failures. Use an isolated machine with the same path for a recovery drill.
4. Verify the recovered project with `check`, `log`, and `status` before making changes.

The CLI currently provides local linear history. Branches, merges, remote synchronization, a desktop GUI, and automatic ignore rules are outside this build. The exclusive lock coordinates ZGit processes. Editors and machine software can still change files independently.

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| PowerShell cannot find `zgit` | Run the full path with `&`, check `Get-Command zgit`, and reopen PowerShell after changing Path. |
| A runtime DLL is missing | Copy the matching three UCRT64 DLLs beside the executable. Avoid mixing toolchains. |
| Linker reports undefined references | Build all project `.cpp` files together from the source root. |
| No repository found | Check `Get-Location`. Open the correct project or initialize it once. |
| No valid previous commit | For a new project, stage and commit files. For an existing history, run `check` and investigate errors. |
| File changed after staging | Review the latest contents, then run `add` again on that path. |
| Restore blocked by a nonempty index | Review `status` and preserve the intended staged work. Unchanged staged entries can also block restore. Avoid editing the index by hand. |
| Repository busy or lock unavailable | Wait for other ZGit commands, including prompts, to finish. Check write permissions on `.ivcs`. |
| JSON command appears stalled | Provide the required name and any confirmation through standard input. |
| Interrupted operation detected | Preserve a complete backup and follow [recovery](#zgit-recover). |
| Invalid snapshot, missing object, or checksum mismatch | Stop writes, preserve the evidence, and inspect a known-good backup. Recovery cannot reconstruct arbitrary missing data. |
| Audit write failed | Check permissions and free space. Inspect history and status before retrying because the operation may already have taken effect. |

To remove the application, remove its folder from your user Path and remove the installed program files. Keep project folders and their `.ivcs` directories intact to retain history.

