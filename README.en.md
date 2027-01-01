<h1 align="center">TS3ImeFix</h1>

<p align="center">An input method (IME) patch for The Sims 3 that reduces crashes when typing Chinese, Japanese and similar languages</p>

<p align="center"><a href="README.md">中文</a> | <b>English</b></p>

> [!WARNING]
> **This is a test version and still needs testing.** It has only been used on the author's computer so far. Results on other computers, input methods and game versions are unknown. Back up your saves before using it. [Test reports](#feedback) are welcome.

## Overview

TS3ImeFix is an ASI plugin for input methods that ask you to pick from a list of candidates, such as those for Chinese and Japanese. Windows handles the typing and candidate selection, and the plugin then passes the finished text to the game's text box. This avoids the game code that causes the crash.

## The problem

When you use one of these input methods in a game text box, the game may freeze as the candidate window opens and then crash.

Analysis of crash dumps points to the game's own input method code. Each time you start typing pinyin or kana, the game gives another thread the address of a temporary variable on the main thread, and that thread writes to it later. By then the memory may be in use for something else. The write corrupts that data, and the game may crash.

## How it works

1. The plugin receives input method messages before the game does and passes them to Windows.
2. The input method itself displays the pinyin or kana being typed and the candidate window.
3. Once you confirm the text, the plugin sends it to the game's text box.

The faulty game code no longer receives these messages, so it does not perform that write.

## Benefits

- Fewer crashes caused by typing in the game.
- The input method shows its own candidate window, so you choose candidates as usual.
- No game files are modified. Removing the plugin restores the original behavior.
- There is nothing to configure. It takes effect once installed.
- The text you type is never saved or uploaded.

## Limitations

- It only addresses the cause described above. Crashes with other causes are not affected.
- Windows and the input method decide where the candidate window appears. It may not be next to the cursor in the game.
- Only the Windows version of the game is supported, with `TS3W.exe` or `TS3.exe` as the main program.

## Installation

1. Check that `Game\Bin` in the game's installation folder already contains an ASI loader, such as `ddraw.dll`. If not, install the Win32 version of [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) first. Do not overwrite an existing loader.
2. Put [`dist/TS3ImeFix.asi`](dist/TS3ImeFix.asi) into `Game\Bin`.
3. Restart the game.

To disable the plugin, close the game and delete `Game\Bin\TS3ImeFix.asi`.

## Test status

Tested on Windows 11 with the Steam version 1.67.2.

| Item | Result |
| --- | --- |
| Automated tests with a simulated window | Passed. Covers typing, candidates, cancelling, ordinary keys, Chinese and Japanese characters, and both load orders with another window plugin |
| Typing Chinese in the game | About 90 Chinese messages were sent from 2026-12-28 to 12-31, and the system log shows no further crash of this kind. The sample is too small to confirm that the problem is solved |
| Typing Japanese, Korean and other languages in the game | Not tested |
| Different Chinese input methods | Not tested individually |
| Full screen, borderless and windowed modes | Not tested individually |
| Other computers and game versions | Not tested |
| Use alongside other ASI plugins | Not tested systematically |

## Feedback

Please report results in [Issues](https://github.com/augufox/TS3ImeFix/issues). Reports that everything works are just as useful. If possible, include:

- Game version and source, such as Steam or the EA App
- Windows version, input method and display mode
- Other ASI plugins you have installed
- For a crash, the time it happened and the "Faulting module name" and "Fault offset" shown in Windows Event Viewer

## Building from source

Install the Visual Studio C++ build tools (x86), then run `build.cmd`. It compiles the plugin and runs the simulated window tests. The output is placed in `build\`.

For debugging, read the `TS3ImeFix.Status` property of the game window: 1 means active, 2 typing received, 4 candidates received, 8 text sent to the game. The values are added together.

## License

- You may use, modify and redistribute it free of charge.
- Keep the author information and the LICENSE file when you redistribute it or publish a modified version.
- Selling it is not allowed, including under another name.

See [LICENSE](LICENSE) for the full terms: the MIT License with the Commons Clause, which prohibits selling.
