# Upstream merges

This fork follows [picolibc](https://github.com/picolibc/picolibc). A scheduled task
merges the upstream `main` branch into the fork every 3 days.

## Procedure

Each run does these steps:

1. Merge pending work. If the pull request from the last run is open and CI passes,
   merge it. If CI fails, fix it before you start a new merge.
2. Start a branch from the latest `origin/main`.
3. Fetch `main` from `https://github.com/picolibc/picolibc.git` as the `upstream` remote.
4. Count the new upstream commits. If there are no new commits, stop.
5. Merge with `git merge --no-ff upstream/main`. Keep the clang-retro target code
   (MS-DOS, OS/2, Win32, AmigaOS, Atari TOS, OS-9, IRIX) when you resolve conflicts.
   Write each conflict and its resolution in the merge commit message.
6. Build the library and run the tests for the clang-retro targets. Fix the failures
   that the merge causes, in separate commits.
   Run `scripts/check-float-word-order`. It finds libm faults on big-endian targets
   that the GCC builds of upstream do not find.
7. Open a pull request to `main`. Merge it when the `clang-retro toolchain` check passes.

## Commit message

The merge commit has the title `Merge upstream picolibc main (<short hash>)`.
The short hash is the upstream commit that the merge brings in.

## Find the last merge

Use this command to find the last upstream commit that is in the fork:

```sh
git log --merges --grep='Merge upstream picolibc main' -1 --format=%B origin/main
```
