# Privacy

StereoLab's local gallery, editing tools, wallpapers and video player do not require a community account. Photos on your SD card stay local unless you choose to share or submit them. Gallery preferences, caches, edits and exports are stored on the SD card.

## Social Feed

The online service is optional. When you register or use authenticated community features, the service processes your nickname, account ID, authentication credentials, app version, console model category, activity time and content-format compatibility values. It records submitted photos, titles, comments, likes, rewards, moderation decisions and relevant activity limits. Approved submissions and comments can be visible to other users. Submissions are moderated; do not submit photos or information you do not have permission to share.

To reduce abuse and repeated registration, StereoLab uses a console-specific hash scoped to this app. It hashes the value before sending it over HTTPS; the service stores a separate keyed pseudonym. This is a persistent identifier, not anonymous data or hardware attestation. The feature does not read your console serial number, friend code, MAC address or Nintendo account. Anonymous feed browsing does not send this identifier. The server also uses a day-scoped keyed representation of the connecting IP address to rate-limit registrations. Cloudflare may process connection information as part of hosting the service.

The service retains account and moderation records to operate the community and enforce its rules. Removing the local account file does not delete server records. No fixed account-data retention or deletion period is promised here. Contact the maintainer privately through the repository's security contact channel to ask about account access, correction or removal. Do not post authentication tokens, account files or personal information in public issues.

## QR sharing

QR sharing runs a temporary HTTP server on your local network. The QR code contains a session access link; anyone with that link and network access may be able to retrieve the shared photo while the session is active. Stop sharing when finished. Use a trusted network; transfers are not encrypted. Original downloads may include EXIF metadata. The community upload pipeline strips JPEG metadata from the public image copies; visible photo content itself may still identify you or others.

## Local storage

Hidden photos are an organizational feature, not encryption. The original photos may still be visible in Nintendo Camera. Back up your SD card, exports and community credentials before removing local data. Keep `community_auth.txt` and its backup private.

## Updates

Official builds check the configured update service and verify signed update manifests. Network services receive the connection information needed to respond. Self-built copies with no update trust configured do not check the official update server.
