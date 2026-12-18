#pragma once

// JONA's firmware signing key: the PUBLIC half only (D703). The private half lives only in the fork's GitHub
// repository secrets, where the release build signs each JONA_X file; it is never in this repository, a chat,
// SharePoint or a board.
//
// Set 18 Dec 2026 from the key pair Mitch made on Eagles Dare 2 (D703). Before that it was empty. While it is empty:
//   - a JONA board refuses every update over Wi-Fi (an update by USB still works);
//   - jona-build refuses to attach a JONA_X file to a release.
// To set it: paste the "-----BEGIN PUBLIC KEY-----" block (ECDSA P-256) between the quotes, one line per
// line with "\n" at each line's end.
#define JONA_SIGNING_PUBLIC_KEY_PEM                                                                                    \
  "-----BEGIN PUBLIC KEY-----\n"                                                                                       \
  "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEGQUwBPbbrwqs4D8/hIb/tzftux/Q\n"                                                 \
  "3z6PwhwoOTSsDZQHDJ2jJweca1EG4wTKTNuF9Do+aXEbC53KnAky2hJiUQ==\n"                                                     \
  "-----END PUBLIC KEY-----\n"
