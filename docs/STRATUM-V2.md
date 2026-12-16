# Stratum V2 in RC20

RC20 supports authenticated standard and extended mining channels. Both are experimental. Existing V1 and V2 settings carry over. Empty slots default to V1.

## How automatic selection works

Choose **Stratum V2 · Noise** once per pool. NexusOS starts with the extended channel used by RC19. If a compatible server declines that request, closes the connection during negotiation or leaves the open request unanswered for 12 seconds, the miner can retry once on a new Noise connection to the same endpoint. It verifies the same authority again and requests standard jobs. An extended-only server gets no standard retry. A failed certificate check or an invalid authentication tag stops the attempt.

A standard job includes a completed Merkle root. NexusOS keeps that root unchanged and gives the chips distinct sets of eight versions. The ASIC and the software verifier use the same time offset when the version range wraps. Standard jobs omit coinbase data, so the miner cannot derive a block height from them.

The miner log records the active channel type. The dashboard shows V2 for either type. Look for fresh accepted shares on the pool as well as the miner.

## Set up a mixed split

1. Open **Mining pools** and select **Split mining**.
2. Select **Stratum V2 · Noise** in the BTC row. Paste the full pool URL into **Pool address**, or enter the host, port and Base58Check authority public key separately. Obtain the key directly from the pool operator over a trusted channel. The full URL format is `stratum2+tcp://host:port/authority-public-key`.
3. Enter the worker, set the coin ticker to BTC for an unrecognized endpoint, and allocate 50%. The miner authenticates the pool before sending the worker. V2 sends no V1 password. Saving a V2 row replaces its stored password with `x`. If you switch back to V1, re-enter any custom pool password.
4. Select **Stratum V1** in the BCH row. Enter the V1 host, port, worker and password. Set the ticker to BCH and allocate the other 50%.
5. Save the profile or schedule a daily switch. Check both rows on the dashboard for new accepted shares. Protocol labels show the configured connection type. A label alone does not prove a connection or an accepted share.

Use up to four rows totaling 100%. The percentage controls chip allocation. Actual accepted hashrate varies with share timing. In **Primary and backup** mode, set the protocol for each endpoint independently. A V2 connection never retries in plaintext on the same entry. A separately configured V1 backup can still take over.

## Compatibility and troubleshooting

- Use a Noise V2 mining port that accepts standard jobs or extended channels with version rolling. Fixed-version pools, job declaration and template distribution remain unsupported.
- An accurate clock is required to verify the pool certificate. After a cold start allow time for network time synchronization. For persistent handshake errors, check port, key, clock and access to the endpoint.
- If a pool rotates its authority, verify the new public key independently and update saved profiles and schedules. Never enter a private key or wallet seed.
- V2 allocates a separate encrypted connection per active slot. Each channel advertises its fraction of a nominal 6 TH/s for initial difficulty selection. The pool assigns the actual target.
- For extended jobs the miner accepts 4–16 bytes of rolling extranonce, up to 16 bytes of prefix, up to 32 merkle branches, and 16 KiB per incoming frame. The existing ASIC job size limits also apply. Unsupported messages or ambiguous acknowledgments close the session.
- Before downgrading to RC18, save V1 endpoints for each profile and replace any scheduled V2 entries.

## Verification

From the repository root, with a Linux compiler, CMake, OpenSSL development headers and Python with `cryptography` installed, run the following commands.

```sh
cmake -S apps/miner/miner_core/tests -B build-sv2
cmake --build build-sv2 --target test_sv2
ctest --test-dir build-sv2 -R '^sv2$' --output-on-failure
python3 apps/miner/miner_core/tests/test_sv2_interop.py build-sv2/test_sv2
```

The loopback fixture uses a synthetic authority and tests both standard and extended V2 with a simultaneous V1 connection. It checks block header construction and share encoding, verifies pool and chip attribution, and rejects expired or invalid certificates, altered ciphertext, unexpected channels and malformed jobs. It does not submit to a live pool.

On a physical Nano 3S, upgrading to RC20 preserved the saved 50/50 BTC V2 and BCH V1 split. Both pools accepted fresh shares. We then assigned 9% to a temporary local test server while continuing to mine BTC and BCH. The server declined the extended channel and observed a new authenticated handshake followed by a standard channel request. It reconstructed the 80-byte headers and independently verified 25 distinct double-SHA256 proofs, including 22 after doubling difficulty from 256 to 512. These were synthetic test jobs with no payout.

After removing the test row, the two live pools each had six chips and both share counters advanced without rejects during the check. To remove a V2 row, leave its protocol set to V2 while clearing its fields, then rebalance the remaining allocations to 100% and save. Switching the row to V1 before saving can trigger an incomplete-row warning.

The live BTC connection used a private Nexus Pool pilot that requires separate access. Standard-only hardware testing used a local server. We have not verified a third-party standard-only service, a scheduled switch or backup takeover on this release.

## Implementation references

- [Wire message types](https://github.com/stratum-mining/sv2-spec/blob/main/08-Message-Types.md) identify the request, job and share formats used on each channel.

- [Stratum V2 protocol security](https://github.com/stratum-mining/sv2-spec/blob/main/04-Protocol-Security.md) and [mining protocol](https://github.com/stratum-mining/sv2-spec/blob/main/05-Mining-Protocol.md)
- [Bitcoin Core libsecp256k1 v0.7.1](https://github.com/bitcoin-core/secp256k1/tree/1a53f4961f337b4d166c25fce72ef0dc88806618) supplies ElligatorSwift and BIP340. The offline archive in `apps/miner` contains the upstream `src`, `include` and `COPYING` trees. CMake checks its SHA-256 before extraction. The MIT notice is also included in [the source tree](licenses/secp256k1.txt).
- OpenSSL provides ChaCha20-Poly1305, HMAC and the random byte generator.
