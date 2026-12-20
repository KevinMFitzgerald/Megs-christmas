# Household & weather providers

## What counts as evidence

The CYD is a read-only Home Assistant REST client, **not** a Virgin Media router integration. The hub model and a real Home Assistant endpoint have not been verified. A previous local check did not reach the suggested home-assistant hostname or router address. Do not infer identity from SSIDs, private/randomised MAC addresses or fixed equipment.

1. With each person's consent, register their phone with [Home Assistant Companion](https://www.home-assistant.io/getting-started/presence-detection/). Check its tracker in *Developer Tools → States*. A configured [person](https://www.home-assistant.io/integrations/person/) can combine several [device trackers](https://www.home-assistant.io/integrations/device_tracker/).
2. In [USB setup](../SETUP.md), select **homeassistant** and enter your actual base URL, a dedicated account's long-lived access token, and the IDs of these entities. Avoid admin credentials. No reverse proxy path or query string. Use HTTPS with a valid hostname and a chain rooted in ISRG X1/X2. For a trusted private network only, an explicit HTTP base URL is also supported: it resolves once to an RFC 1918 IPv4 address and connects to exactly that address. **Plain HTTP sends the token and location states unencrypted.** Never use it on a shared or public network. Local DNS varies; prefer a reserved LAN IPv4 address for HTTP if name resolution fails. No redirects, imported WiFi credentials, discovery or router scraping.
3. For each member, choose one aggregate person entity **or** the list of mobile trackers. If both are supplied, every entry participates. A person with no reliable tracker should not be inferred Away. Only the short display name appears on screen.
4. Trigger a refresh. Check a fresh Home report, an unavailable tracker, continuous absence through the grace period, a WiFi outage and reconnection. These steps require a paired hub; simulated fixtures do not establish live pairing. Revoke the account token when retiring the device.

### REST contract

Every 15–30 seconds (default 20), or on request, the worker issues [GET /api/states/&lt;entity_id&gt;](https://developers.home-assistant.io/docs/api/rest/) with Bearer authentication. A synthetic response, **not a real entity**, looks like:

```json
{
  "entity_id": "device_tracker.example",
  "state": "home",
  "last_reported": "2026-12-20T18:59:54.001+00:00",
  "last_updated": "2026-12-20T18:32:00Z",
  "last_changed": "2026-12-16T19:00:00Z"
}
```

- A valid matching response updates service refresh time even if its tracker is unavailable. Each tracker needs a recent `last_reported` (fallback: `last_updated` if absent). Not all HA versions send `last_reported`; an unchanged stale report deliberately goes Unknown. Set `device_fresh_minutes` to a reasonable interval for **actual tracker reporting**, not occupancy duration. `last_changed` is used for arrival history only.
- Any fresh `home` wins. Otherwise only **all** fresh `not_home` reports for the full `away_grace_minutes` (default 5) become Away. Named zones, missing/old data, a clock not yet set, failed reads and gaps over two poll periods invalidate evidence. Grace restarts after a gap. There is no transition to Away on an outage.
- During grace or uncertainty, state is Unknown. The last confirmed state and time, last Home report and last arrival are retained separately in RAM, one record per member, reset on power loss. A successful update is not the time of arrival. A failed poll never updates the success timestamp.
- Polls run off the UI task with a rotating first member and a per-cycle budget. At most one connection is active; a slow backend can produce Unknown when the budget expires. HTTP/1.0 identity responses only, 4 KiB header cap, 12 KiB total per response; parsing discards attributes. Network stack DNS lookup can take longer than the 1.5 s TCP/2 s body limits for plain HTTP. TLS uses up to 4 s TCP and 5 s handshake. Limit the list to useful personal mobile signals.
- **off** makes no presence requests. **demo** uses only each member's local `demo_home` flag. Keep the demo label visible. All synthetic HTTP tests are outside the firmware build, in [network.cpp](../tests/network.cpp).

## Local weather

Weather data: [Open-Meteo](https://open-meteo.com/) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); see the [forecast API](https://open-meteo.com/en/docs) and terms. Default: Galway (53.2707, −9.0568). Enabled weather sends the configured coordinates to the provider, **not** the names, presence data or token. Disable it for fully local operation. A replacement HTTPS hostname must implement the same API on 443 with a compatible trusted certificate:

```text
GET /v1/forecast?latitude=53.2707&longitude=-9.0568&current=temperature_2m,weather_code,is_day&timeformat=unixtime
```

A verified TLS request with these parameters from the laptop on 20 December 2026 returned HTTP 200, including `current: {time: 1797793200, temperature_2m: 6.3, weather_code: 3, is_day: 0}`. This is a **host** observation, not an ESP32 connectivity test. The client uses device time for certificate checks and waits for sync or manual time. The [public CA roots](../include/provider_ca.h) are ISRG Root X1 and X2 from Mozilla via [certifi](https://github.com/certifi/python-certifi) (MPL-2.0); [authoritative PEMs](https://letsencrypt.org/certificates/). No insecure fallback. Update the trust material via firmware if the provider rotates to a different root.

Refresh every 15 minutes; retry at 30, 60, 120, 240 and 480 seconds, then 15 minutes. A manual weather refresh can bypass backoff after 30 seconds. Provider time must be within 30 minutes and no more than 60 seconds ahead. Errors, disconnection or old readings mark the value as cached; no valid cache gives neutral weather. A single versioned NVS record includes both request time and observation time, provider and coordinates; no more than one normal write per 15 minutes. Legacy untimed or wrong-location records are not presented as current data.
