# Security policy

## Supported versions

Only the latest release receives fixes. Update the launcher (and convert the game again) before reporting a problem.

## Reporting a vulnerability

Please do not open a public issue for a security problem. Use this repository's private reporting instead: open the
**Security** tab and press **Report a vulnerability**.

Include:

- the launcher version, shown in the launcher's settings (About),
- what the problem is and what it could allow someone to do,
- the steps to reproduce it, and the file that triggers it if there is one (a disc image header, a save, a texture
  pack, a settings file).

You can expect an answer within a few days. Once a fix is released, the report can be made public with credit to
you, if you want it.

## Verifying downloads

Every release lists the SHA-256 of each file in `SHA256SUMS.txt` and carries a build provenance attestation:

```sh
gh attestation verify rhf-recomp-launcher-windows-x64.exe --repo LucaBarden/rhf-recomp
```

Only download the launcher from this repository's releases page.
