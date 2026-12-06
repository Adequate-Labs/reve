# Add a device Wi-Fi hotspot as a second transfer transport

Proposed on 2026-12-06; agreed in planning conversation the same day. Implementation not yet started.

Transfer mode will gain an access point mode (softAP): the ornament broadcasts its own Wi-Fi network, and a phone connects to it directly to reach the upload server. A DNS responder may redirect all lookups to the device so the upload page opens automatically as a captive portal. This exists alongside station mode from [ADR 0009](0009-use-existing-wifi-for-transfer.md); it does not replace it.

Context: station mode requires Wi-Fi credentials, which today only arrive through the USB flasher's Improv step ([ADR 0005](0005-improv-wifi-provisioning.md)). That is fine for technical users but not for a gift recipient who receives a pre-flashed device. A hotspot needs no credentials and no other network.

Trade-off: a phone on the ornament's hotspot has no internet through Wi-Fi. Phones usually fall back to cellular data, and the companion app ([ADR 0012](0012-companion-app-separate-repo.md)) joins the hotspot programmatically and can hold its own internet session for fetching cloud videos. The browser fallback path may still hit the "no internet" prompt on Android. Station mode remains the better transport for provisioned devices on home networks.
