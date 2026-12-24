# Security Policy

## Reporting a vulnerability

Please report security problems privately through
[GitHub's private vulnerability reporting](https://github.com/koedame/Tenbyo/security/advisories/new).
Do not open a public issue for them.
We will reply within 7 days to confirm that we received your report.

## Supported versions

Security fixes are applied to the latest version on the `main` branch only.

## What counts as a vulnerability

Tenbyo draws into a frame buffer and sends it to a display. We treat these as vulnerabilities:

- Text, numbers or images passed to the library making it read or write outside its buffers.
- The tools in `extras/` running code or writing files that the command line did not ask for.

The PIN screen in the `Station` example is a user interface sample. It does not limit attempts and is not a
security feature.
