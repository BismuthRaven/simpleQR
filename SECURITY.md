# Security Policy

## Supported Versions

Security fixes are applied to the latest release on the default branch.

| Version | Supported |
|---|---|
| Latest release / `main` | :white_check_mark: |
| Older releases | :x: |

## Security Model Notes

`simpleQR` decodes untrusted QR payloads from screen regions:
- Only validated `http://` and `https://` URLs enable the **Open Link** button (`ShellExecuteW`).
- Other URI schemes (`javascript:`, `file://`, `ms-msdt:`, custom app protocols, UNC paths) and control characters are treated strictly as plain text.

## Reporting a Vulnerability

Please **do not** open a public GitHub issue for suspected security vulnerabilities (such as URI validation bypasses, memory safety bugs in QR decoding, or privilege/execution issues).

Instead, please report vulnerabilities privately via **[GitHub Private Vulnerability Reporting](../../security/advisories/new)** on this repository. Include:
- A description of the issue and its potential impact
- Steps or a sample QR payload/image to reproduce

We will review reports promptly and coordinate a fix before public disclosure.
