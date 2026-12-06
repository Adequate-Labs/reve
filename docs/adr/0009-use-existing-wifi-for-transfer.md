# Join an existing Wi-Fi network for video transfer

Accepted; recorded retrospectively on 2026-12-06 from `docs/transfer.md`.

Transfer mode uses Wi-Fi station mode: the ornament joins an existing network rather than creating its own hotspot. The documented reason is to let a phone keep its internet connection while sending files, including when fetching videos from Google Photos. A device hotspot is the alternative, but would require the phone to join the ornament's network instead.

The consequence is that transfer depends on an existing network and provisioned credentials, and the browser must be able to reach the ornament on that network. USB serial provisioning of those credentials is a separate decision covered by [ADR 0005](0005-improv-wifi-provisioning.md).
