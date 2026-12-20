# Security policy

ImPoor runs inside your DAW, so security problems matter. It makes no network
connections, collects no data and reads or writes files only when you load or
save a preset.

## Reporting a problem

Please do not open a public issue for a security problem. Use GitHub's
**Report a vulnerability** button on the repository's **Security** tab instead,
so the report stays private until a fix is out.

Include what you did, what happened, and the ImPoor version (shown on the
release you downloaded).

## Downloads

Only download ImPoor from this repository's **Releases** page. Each release
lists the SHA-256 checksum of its zip file so you can check your download:

```powershell
Get-FileHash .\ImPoor-v0.1.0-windows-x64.zip -Algorithm SHA256
```

The binaries are not code-signed, so Windows SmartScreen may warn you about the
standalone app.
