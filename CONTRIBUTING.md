# Contributing to simpleQR

Thank you for your interest in contributing to **simpleQR**!

## Design Philosophy

`simpleQR` is intentionally small, fast, and dependency-free:
- **Minimal footprint:** Near-zero idle CPU and minimal RAM usage.
- **Single native binary:** Pure Win32 C++20 + vendored C (`quirc`), statically linked, with no external runtimes, background services, or installer bloat.
- **Clean lifecycle:** Per-user install/uninstall with zero leftover files or registry clutter.

Please keep this scope in mind when proposing new features. If you want to propose a larger change, open an issue first so we can discuss whether it fits the project's goals.

## Reporting Bugs & Requesting Features

- Search existing [Issues](../../issues) before opening a new one.
- For bugs, include your Windows version, display/DPI setup (especially multi-monitor configurations), and steps to reproduce.

## Pull Request Workflow

1. **Fork and branch** from `main` (or the default branch).
2. **Build locally** with CMake and MSVC (`/W4`, `/permissive-` must pass cleanly without new warnings):
   ```powershell
   cmake -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release
   ```
3. **Keep changes focused:** One logical change or fix per pull request. Avoid unrelated formatting or refactoring noise.
4. **Match existing style:**
   - Modern C++20 where helpful, straightforward Win32 API usage, RAII/clean resource cleanup for GDI/USER handles.
   - Comments only where intent or Win32 edge cases are non-obvious.
5. **Open a Pull Request** describing *what* changed, *why*, and how you tested it.

## License

By contributing to `simpleQR`, you agree that your contributions will be licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`), matching the [LICENSE](LICENSE) file in this repository.
