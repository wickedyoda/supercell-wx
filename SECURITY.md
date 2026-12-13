# Security Policy

## Supported Versions

Security fixes are applied to the current release line. Please make sure you are running the latest release before reporting an issue.

| Version | Supported |
| ------- | --------- |
| latest release | yes |
| older releases | best effort — upgrade first |

## Reporting a Vulnerability

Please **do not open a public issue** for a security problem.

Report privately through GitHub's private vulnerability reporting on this repository
(**Security → Report a vulnerability**), which opens a draft advisory visible only to the
maintainers.

Include:

- the affected version and platform (desktop OS or Android build)
- build identification where available (for example the APK SHA-256)
- reproduction steps, or a minimal file/URL that triggers the issue
- the impact you believe it has

## Scope

In scope:

- memory-safety and parsing flaws in the application and its bundled libraries
- unsafe handling of downloaded content (radar products, placefiles, archives, map data)
- TLS or credential handling in the application itself
- privacy defects — any network request, logging or storage that contradicts `PRIVACY.md`

Out of scope:

- vulnerabilities in third-party data providers or their servers
- issues that require a rooted device or a modified application package
- denial of service from deliberately enormous user-supplied files on the user's own device

## What to Expect

- acknowledgement of the report
- an assessment of severity and affected versions
- a fix in the next release where the issue is confirmed, with credit in the release notes if
  you would like it

## Dependency Security

Bundled third-party libraries are tracked and upgraded; the Android package's OpenSSL, libcurl,
libxml2, SQLite, libpng, libtiff and zlib versions are audited against published advisories at
release time. Reports about a bundled library version are welcome and will be treated as
in scope when the application actually exercises the affected code path.
