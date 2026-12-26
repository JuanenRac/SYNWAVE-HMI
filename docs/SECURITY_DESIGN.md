# Security design of the screen

To report a vulnerability see [SECURITY.md](../SECURITY.md). Behaviour and limits are described in [PANEL.md](PANEL.md).

- The only order the screen sends to the equipment is the request to mute RF, after a question; it cannot arm or transmit. It needs no code, so that anyone at the screen can silence the equipment.
- The server over the network, plain HTTP and both ways of updating start off.
- The token is never shown again and is forgotten when the server address changes or another certificate is paired. Use one of an `operator`, never of an administrator.
- Over HTTPS the screen sends the token only to the certificate whose SHA-256 fingerprint a person confirmed when pairing; without one it does not connect. Plain HTTP, off by default, reaches only addresses of the local network.
- **Limit:** pairing trusts what the person confirms: a fingerprint accepted without comparing it protects nothing. A `.local` name is resolved by the network.
- An update starts only with a good Ed25519 signature, a newer version and the right project inside the image, and is rolled back when it does not stay up.
- Installing from the screen, restarting it, resetting its settings and switching plain HTTP on need a technician code and a confirmation. Installing is not offered while the equipment transmits. The code is set on the screen, only its salted hash is kept, and wrong attempts are limited.
- A user's PIN is checked by the server, never by the screen: the screen sends it once over HTTPS to the paired certificate and keeps only the short session it gets, in memory. The server limits that session whatever the role (no arming, transmitting or administration), and the screen signs out after five minutes without a touch.
- Over the USB link the lists of stations, audio inputs and alarms are only shown: nothing but the request to mute is written through it.
- The settings can be saved to and imported from a microSD card, off by default. The file carries no technician code, PIN, session or certificate; the Wi-Fi password and the token only when switched on, and then encrypted with a passphrase that is not kept. An import is shown and confirmed first and cannot switch a protection off. The strength of the encrypted part is that of the passphrase: whoever holds the card can try passphrases at their own pace.
- Phones paired over the Wi-Fi of the screen are off from the factory, in the screen and in the computer. The screen only carries their bytes: the encrypted channel ends in the computer and no key of a phone is kept here. Opening the page asks for the technician code where one is set; a pairing window lasts two minutes and serves one phone; a phone is removed with two touches. Who sees the QR can pair: open it with the screen in sight. A paired phone gets no rights by itself: the person signs in with their own user.
- **Limit:** settings, Wi-Fi password and token are kept in NVS, which is not encrypted: whoever has the board can read them.
