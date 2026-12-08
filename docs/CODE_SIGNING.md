# Code signing policy

BarryStroke is free, open-source software (MIT). Its Windows installer is
currently **unsigned**, so Windows shows an "Unknown publisher" prompt before it
runs. This page explains why, what it does and does not mean, and how the project
intends to fix it.

## What the warning means

Windows shows that prompt for any program it cannot trace to a certificate it
trusts. It is not a virus warning and it does not mean anything was found to be
wrong with the file - Windows Bitdefender-style checks are separate from this. It
means: *"I cannot verify who built this."*

For an unsigned installer the prompt looks like one of these:

- a blue **Windows protected your PC** box, where you click **More info** then
  **Run anyway**
- **Unknown publisher** in the User Account Control prompt, where you click **Yes**

Uninstalling is unaffected: **BarryStroke** appears in **Settings → Apps** and
removes cleanly.

## How to verify a download yourself

Every release publishes a SHA-256 checksum for each file. Compare the file you
downloaded against the release page:

```powershell
Get-FileHash .\BarryStroke_2.1.2_Setup.exe -Algorithm SHA256
```

A matching hash means the file is byte-for-byte the one built from this
repository. That is a stronger guarantee than a signature gives you about the
*contents*, though a signature additionally proves *who* built it.

You can also build it yourself - `build-install.bat` on Windows - which needs no
download at all.

## Why it is unsigned

Authenticode certificates are issued by commercial certificate authorities and
cost money every year. Since March 2026 a publicly trusted code signing
certificate is also capped at 460 days of validity, so it must be renewed more
often than it used to be. This project has no revenue to pay for one, and
signing is not something a free tier of a CA provides to individuals.

## The plan

Two routes are viable for a project like this. Both end the "Unknown publisher"
prompt.

| Route | Cost | Publisher name users see | Notes |
|---|---|---|---|
| **SignPath Foundation** | Free | SignPath Foundation | For OSI-licensed open-source projects with release history. Requires a published code signing policy (this page), MFA for all maintainers, and per-release manual approval. |
| **Azure Trusted Signing** | ~$10/month | Your own name | Requires a paid Azure subscription. Individual applicants must be in the USA or Canada; organisations additionally in the EU, UK, Australia, NZ, Japan, South Korea, Singapore, Switzerland, Norway, Israel. |

This project is MIT licensed with no commercial dual-licensing and has published
releases, so it meets the SignPath Foundation criteria. Applying there is the
intended path; until an application is accepted, releases stay unsigned and this
page stays accurate.

**Note on expectation:** neither route makes the warning vanish instantly for a
brand-new release. Windows builds reputation per signing identity over time, so
the first signed releases may still prompt, less and less as releases accumulate.
Only an extended-validation certificate used to skip that, and that behaviour was
removed in 2024.

## If signing is added

The build already supports it without touching any source file. `release.yml`
signs the installer when a certificate is available and skips signing otherwise,
so nothing here becomes stale:

```bash
# the SignPath integration replaces this with a server-side signing step
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 \
  /f certificate.pfx /p "$PASSWORD" BarryStroke_2.1.2_Setup.exe
```

Wiring it up means adding the certificate as an encrypted repository secret and
one `signtool` step in the Windows job. No code in `src/` changes.

## Verifying a signed build

```powershell
Get-AuthenticodeSignature .\BarryStroke_2.1.2_Setup.exe | Format-List
```

`Status` reads `Valid` and `SignerCertificate` names the publisher. An unsigned
file reports `NotSigned`, which is the current state.
