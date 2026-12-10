#pragma once

// Public half of the firmware signing key (EC P-256, PEM).
//
// While this is empty the player accepts update images that match the
// manifest's SHA-256 but carry no signature, and says so on the serial log.
// Once a key is set here, every pulled update and every uploaded image must
// be signed with the matching private key (the FIRMWARE_SIGNING_KEY secret
// in CI), unless "allow unsigned uploads" is turned on for manual uploads.
//
// Make a key pair once (see esp/OTA.md):
//   openssl ecparam -name prime256v1 -genkey -noout -out tapestry-fw-signing.pem
//   openssl ec -in tapestry-fw-signing.pem -pubout
// and paste the public key below, one quoted line per PEM line, like this:
//
// static const char OTA_PUBLIC_KEY_PEM[] =
//   "-----BEGIN PUBLIC KEY-----\n"
//   "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE...\n"
//   "...\n"
//   "-----END PUBLIC KEY-----\n";
static const char OTA_PUBLIC_KEY_PEM[] = "";
