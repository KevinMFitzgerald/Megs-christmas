# Presence architecture

## Current findings

- The connected ESP32 display is working, but the workstation could not reach
  `homeassistant.local:8123` or `192.168.0.1`. This does not establish whether
  Home Assistant exists at another address or whether this workstation is on
  Meg's home network.
- The Virgin Hub model is unknown. Virgin Media's setup pages cover Hub 3, 4,
  5, and 5x variants. Their settings page is normally at `192.168.0.1`; the
  Admin / Info page shows model and firmware details. See [Virgin Media Hub
  settings](https://www.virginmedia.com/help/broadband/virgin-media-wifi-not-working).
- Home Assistant's device tracker model supports phone location sources and
  router connection sources. Its person entities can combine multiple
  trackers, and the states `unknown` and `unavailable` are distinct from away.
  See [Device tracker](https://www.home-assistant.io/integrations/device_tracker/)
  and [Person](https://www.home-assistant.io/integrations/person/).
- Home Assistant documents the Companion app as a phone location tracker and
  recommends combining trackers when appropriate. See [Presence detection with
  your phone](https://www.home-assistant.io/getting-started/presence-detection/).
- A native Virgin Hub presence integration has not been confirmed. Hub-specific
  support must be checked after identifying the exact model and software.

## Recommended source of truth

Use Home Assistant `person` entities, with each household member's Companion
app device tracker as the first source. If the confirmed Virgin Hub model has a
maintained integration that exposes connected clients, add that tracker to the
same person as a second signal. This combines phone location with local Wi-Fi
association without relying on ESP32 packet sniffing or assuming that every
connected device belongs to a person.

## ESP32 interface

When a Home Assistant instance is confirmed, poll only the configured person
entities every 20 seconds using the read-only REST endpoint
`GET /api/states/<entity_id>`. Home Assistant requires a bearer token and
returns the entity state and `last_changed`; see its [REST API
reference](https://developers.home-assistant.io/docs/api/rest/). Keep the token,
base URL, and household entity list in local ignored configuration, not in
application source.

Map `home` to the green Home state and `not_home` to grey Away. Keep
`unknown`, `unavailable`, HTTP errors, and stale responses visibly unavailable
rather than treating them as Away. The person names and entity IDs belong in
configuration so the UI can render any household list.

If Home Assistant is not installed, the Christmas screen remains independent.
Presence should stay unavailable until a supported tracker source is chosen;
the Virgin Hub's connected-device list can be used as evidence only after its
model and integration support are confirmed.
