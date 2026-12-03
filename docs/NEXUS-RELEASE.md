# Building and verifying a release

NexusOS uses the Canaan SDK build flow, the three Git submodules pinned by the repository, and the XuanTie Yocto revision and archive digest pinned in `build.sh`. Run `./build.sh setup` before starting the build. The [SDK guide](BUILD.md) describes the host requirements and build outputs.

The RC10 release configuration uses these environment variables. Replace the paths with your own signer and matching PEM **public** key. The external signer takes the AUP header on standard input and returns its binary RSA signature on standard output. Keep the private key outside the checkout and image.

```sh
CANAAN_FW_TYPE=Release CANAAN_IMAGE_TYPE=nexus AUP_VER=10 \
AUP_SIGN_CMD=/absolute/path/to/your/signer \
AUP_VERIFY_KEY=/absolute/path/to/your/public.pem \
./build.sh nano3s -v=10
```

The upstream SDK includes publicly known keys for development and test fixtures. Official NexusOS releases use a separate signing identity. The RC10 verifier pins the fingerprint of the release public key. Images produced with other signing identities require a verifier configured for that identity.

To verify the official downloads with Python and the `cryptography` dependency installed, run this from the repository root with the release files in the current directory.

```sh
python test/scripts/check_nexus_images.py NexusOS-Nano3S-RC10.kdimg \
  NexusOS-Nano3S-RC10.aup docs/keys/nexus-ota-public.pem --revision 10
```

The release includes a SHA-256 file manifest. The OTA signature is the authentication check. The USB image and OTA contain matching firmware components; USB also initializes device data. See the [component source index](release/rc10/sources.md), [root filesystem licenses](release/rc10/rootfs-licenses.txt) and [application licenses](release/rc10/app-licenses.txt). The SDK, component pins, patches, configurations and scripts in this repository provide the build inputs alongside the upstream sources referenced by its recipes.

## Publishing a dashboard update

Update the README feature list and the release's public changelog with every user-facing change. Describe how to use it, the first supported version and the scope of hardware testing. Review screenshots for private device and pool details.

The dashboard follows the repository's **latest public release**. Use the matching two-digit source tag (for example, `rc11`), the exact OTA filename and GitHub's SHA-256 asset digest. Drafts, prereleases and source-only tags do not produce an install button.

Once images and corresponding sources are ready for public distribution, push the source tag for the exact build. Run the command below from the checkout with Python 3, the `cryptography` package and an authenticated GitHub CLI. The script verifies the signed OTA against the USB image and production public key, computes the checksums and creates a draft with only the two images, checksums and named changelog. Add `--verify-only` for an offline check.

```sh
python3 test/scripts/draft_nexus_release.py rc11 /path/to/RC11 docs/release/rc11/notes.md
```

Review the draft's assets, corresponding sources and release notes on GitHub. Publish it as a regular release and mark it **Latest** when it is ready for owners. Keep test builds as prereleases. Treat published OTA assets as immutable and use a higher revision for corrections.
