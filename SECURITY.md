# Reporting security concerns

The current public test release is HD50d (v1.1.0-public.1) for Windows and Linux x64. The macOS target is experimental. The published Windows builds are unsigned.

For a suspected security vulnerability, open this repository’s **Security** tab and choose **Report a vulnerability**. If the button is missing, use a public issue only to request that private reporting be enabled. Keep technical details private.

Include the affected build and platform, the unexpected behavior, the potential impact and a minimal description of how it happened. Never attach a ROM, installed game data, private saves, credentials, personal paths or a complete memory dump.

For ordinary playtest feedback or setup problems, use **Issues** instead.

## Checking a download

Use the versioned **Releases** page for this repository. Compare the SHA-256 value of the downloaded archive with its entry in the checksum file for the same release. A matching checksum checks file integrity. It does not establish the publisher’s identity or guarantee a safe executable.

If a check fails or security software blocks a file, stop and report the filename, build, expected and observed hashes, and any detection name. Keep security protections enabled. Use a standard user account and a separate private folder for each test build.
