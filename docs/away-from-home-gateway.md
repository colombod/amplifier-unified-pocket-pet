# Reach a home gateway from a travelling device

This is an implementation guide for an alternative to running Tailscale on the ESP32. The current firmware’s authenticated voice and inbox clients dial a configured private IPv4 address. The USB gateway probe tests a separate native tunnel. Entering a public hostname in the current setup form does not enable either public route below.

## Pick where the private connection lives

| Route | What the device does | What runs elsewhere |
| --- | --- | --- |
| Home tunnel | Connects over verified HTTPS/WSS to one stable public hostname | An ngrok agent on the gateway computer forwards to a loopback ingress adapter. The existing gateway owns the Unified session. |
| Hosted relay | Uses the same device transport | A long-running relay owns the public connection and reaches the home gateway through Tailscale. Vercel can host configuration and deployment UI. |

For a first implementation, use the home tunnel. It preserves the existing gateway process, provider credentials and conversation owner. Use a hosted relay when you need an independently hosted point of entry. Both introduce a service that can see device traffic where TLS terminates. Choose the service, retention settings and permitted destination with the owner before deployment.

### Preserve the existing firmware when a travel router is available

A travel router can provide the device’s Wi-Fi and use the phone hotspot as its uplink. With a home subnet router and a routed return path, the firmware can dial the same private gateway IPv4 address, send its existing LAN Host header and verify the same certificate. Use non-overlapping travel and home subnets. Advertise only the required destinations, approve routes, and grant the travel device access to the gateway port. Verify both directions and the actual TCP path from a client behind the travel router before trying the device. This option needs routing hardware travelling with the device. It is a separate topology from testing the ESP32 directly on the phone hotspot. [Tailscale site-to-site configuration](https://tailscale.com/docs/features/site-to-site)

## Implement the device change once

1. Add a distinct public-gateway transport mode. Keep private LAN as the default and preserve existing NVS records. In phone and paired USB setup, accept an HTTPS hostname, display the selected mode and host, and keep stored secrets on blank input.
2. Resolve that hostname on the device. Use it for certificate hostname verification, TLS SNI, and the HTTP authority. Fix the production public port to 443 unless the deployment requires an explicitly supported port. Reject scheme changes, redirects, arbitrary URL paths and secret-bearing URLs. Send the device bearer only to the configured origin.
3. Apply the endpoint to both the voice transport in `bridge_transport.c` and the inbox client in `attention.c`. Keep the current voice owner, buffers, Wi-Fi priorities, turn identifiers, backpressure and mic-off rules. Keep TLS and connection work off the UI and codec tasks. Regression-test the original LAN mode using its existing authority and certificate-name rules.

## Run a home tunnel with ngrok

1. Run the normal private gateway and verify its existing tailnet listener. The following command sends no credentials. With the actual gateway hostname, the expected response is 401 and curl must accept the certificate. [Gateway deployment guide](../bridge/deploy/README.md)

   ```sh
   curl --max-time 10 -sS -o /dev/null -w '%{http_code}\n' \
     "https://${GATEWAY_FQDN}:9443/v1/pet/live"
   ```

2. Implement a loopback-only HTTP/1.1 ingress adapter on port 8787. Permit exactly `GET /v1/pet/live` for the WebSocket upgrade and `GET` or `POST /pocket/attention` for inbox reads and receipt dismissal. Enforce exact paths and methods, bounded bodies, upgrade rate limits and concurrent session limits before forwarding. Reject unrecognised origins and unexpected WebSocket subprotocols. Forward the device bearer and validated dismissal header. Connect only to the fixed private gateway, verify its TLS certificate, and set the upstream Host to the gateway’s exact tailnet FQDN and port. Preserve upgraded frames in both directions, flow control, and close propagation. The home gateway still checks the bearer before starting a call.
3. Test the adapter on loopback first. With the owner’s approval and an assigned HTTPS domain, run this on the gateway computer. The agent uses its separately provisioned credential. Disable detailed cloud capture and review retention before sending audio. The local inspection switch controls the agent inspector. [ngrok CLI](https://ngrok.com/docs/gateway/agent/cli) · [WebSockets](https://ngrok.com/docs/using-ngrok-with/websockets) · [What ngrok can see](https://ngrok.com/docs/gateway/security-dev-productivity/what-data-ngrok-can-see)

   ```sh
   ngrok http http://127.0.0.1:8787 --url "https://${PUBLIC_GATEWAY_HOST}" --inspect=false
   ```

4. From a separate network, repeat the unauthenticated GET against the public origin on 443. Check the rejection also appears at the intended private gateway. Test a valid upgrade with a provider-free fixture before authorizing a live conversation. Stop the ngrok agent to withdraw the public endpoint.

## Host a relay alongside a Vercel app

Deploy the same narrow adapter to a host that supports persistent connections and a Tailscale client. Terminate verified public TLS on 443. Give the relay its own tagged Tailscale identity and allow that identity to reach only the home gateway on TCP 9443. Check the effective tailnet policy for any broader grants. The home gateway retains exclusive ownership of its Unified pairing and handles authorization for each device. [Tailscale policy](https://tailscale.com/docs/reference/syntax/policy-file)

A Linux VM can use its normal Tailscale interface. A container without a TUN device can run `tailscaled --tun=userspace-networking --socks5-server=127.0.0.1:1055`. Configure the upstream TLS/WebSocket dialer explicitly to use this private SOCKS endpoint, then verify the gateway certificate over that connection. Keep node state or an appropriate ephemeral enrollment credential in the hosting platform’s secret store. [Tailscale userspace networking](https://tailscale.com/docs/concepts/userspace-networking)

For a Vercel deployment, point the setup UI at the relay’s stable public origin. Vercel also documents native WebSockets on Fluid Compute in public beta. Each socket is pinned to an instance and bounded by function duration. Before putting media there, demonstrate the private upstream route in that runtime, preserve request identity across reconnects and deployments, and test duration expiry during playback and while waiting for a reply. A Vercel deployment alone does not establish tailnet routing. Keeping the long-running relay on its own host avoids coupling a voice session to a function lifetime. [Vercel WebSockets and limits](https://vercel.com/kb/guide/do-vercel-serverless-functions-support-websocket-connections)

## Acceptance before enabling public mode

- Run the existing LAN audio, touch, mic-off, lifecycle and impaired-link suites. Exercise the new adapter with a provider-free duplex fixture. Record application-level sequence continuity, maximum queue depth, microphone drops, late playback and close propagation in both directions.
- From a cellular-backed hotspot, read the actual associated SSID on the board. Verify an unauthenticated 401 over trusted TLS end to end with the microphone off. Reject a wrong certificate, redirected request, wrong bearer and unrelated path before any provider or Unified call.
- With a separately authorized voice test, compare the same prompt and playback on LAN and through the relay. Force a disconnect after an accepted turn and while audio plays. The microphone must close on schedule, the accepted turn must execute once, and a late reply or new gateway question must remain available through the inbox.
- Leave the known-good LAN route selectable. If the relay fails its quality checks, disable public mode and stop the tunnel or relay. Preserve the saved LAN profile and conversation binding.
