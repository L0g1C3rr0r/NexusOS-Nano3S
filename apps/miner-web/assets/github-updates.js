/* SPDX-License-Identifier: MIT */
(() => {
    'use strict';
    const installed = '@NEXUS_REVISION@';
    const repo = 'L0g1C3rr0r/NexusOS-Nano3S';
    const releaseRoot = 'https://github.com/' + repo + '/releases';
    const checkButton = document.getElementById('github-check');
    const installButton = document.getElementById('github-install');
    const notice = document.getElementById('github-notice');
    const status = document.getElementById('github-state');
    const current = document.getElementById('github-installed');
    const published = document.getElementById('github-published');
    const notes = document.getElementById('github-notes');
    const link = document.getElementById('github-release');
    let selected = null;
    let checking = false;

    function show(message) {
        if (status) status.textContent = message;
    }

    function clearRelease() {
        selected = null;
        if (installButton) installButton.hidden = true;
        if (notice) notice.hidden = true;
        if (notes) notes.textContent = '';
        if (link) link.hidden = true;
    }

    async function readReleases(path, signal, allowMissing = false) {
        const response = await fetch('https://api.github.com/repos/' + repo + '/releases' + path,
            {credentials: 'omit', referrerPolicy: 'no-referrer', signal});
        if (allowMissing && response.status === 404) return null;
        if (!response.ok) throw new Error('GitHub returned HTTP ' + response.status);
        return response.json();
    }

    async function check() {
        if (checking || (installButton && busy)) return;
        clearRelease();
        if (!/^[0-9]{2}$/.test(installed) || installed === '00') {
            if (published) published.textContent = 'Unavailable';
            show('GitHub updates are unavailable for this build.');
            return;
        }
        checking = true;
        if (current) current.textContent = 'RC' + installed;
        if (published) published.textContent = 'Checking…';
        if (checkButton) checkButton.disabled = true;
        show('Checking GitHub for an update…');
        const controller = new AbortController();
        const timeout = setTimeout(() => controller.abort(), 15000);
        try {
            const [release, releases] = await Promise.all([
                readReleases('/latest', controller.signal, true),
                published ? readReleases('?per_page=100', controller.signal) : []
            ]);
            if (published) {
                const versions = releases.concat(release || []).filter(r => !r.draft && /^rc[0-9]{2}$/.test(r.tag_name));
                versions.sort((a, b) => b.tag_name.localeCompare(a.tag_name));
                const newest = versions[0];
                published.textContent = newest ? newest.tag_name.toUpperCase() +
                    (newest.prerelease ? ' (prerelease)' : '') : 'None published';
            }
            if (!release) {
                show('Miner up to date. No regular firmware release is available.');
                return;
            }
            const match = /^rc([0-9]{2})$/.exec(release.tag_name);
            if (!match || release.draft || release.prerelease) {
                show('No compatible public release is available.');
                return;
            }
            const rev = match[1];
            if (rev <= installed) {
                show('Miner up to date.');
                return;
            }
            const name = 'NexusOS-Nano3S-RC' + rev + '.aup';
            const asset = release.assets.find(a => a.name === name && a.state === 'uploaded' &&
                a.browser_download_url === releaseRoot + '/download/rc' + rev + '/' + name);
            if (!asset || !/^sha256:[a-f0-9]{64}$/.test(asset.digest) ||
                    !Number.isSafeInteger(asset.size) || asset.size <= 2048 || asset.size > 64 * 1024 * 1024) {
                show('RC' + rev + ' has no compatible OTA download with a checksum.');
                return;
            }
            selected = {rev, size: asset.size, sha256: asset.digest.slice(7)};
            show('Update RC' + rev + ' available · ' + (asset.size / 1048576).toFixed(1) + ' MiB');
            if (notice) {
                notice.textContent = 'RC' + rev + ' firmware update available · View changes';
                notice.hidden = false;
            }
            if (notes) notes.textContent = release.body || 'No changelog supplied.';
            if (link) {
                link.href = releaseRoot + '/tag/rc' + rev;
                link.hidden = false;
            }
            if (installButton) installButton.hidden = false;
        } catch (error) {
            if (published) published.textContent = 'Could not verify';
            show('Could not check GitHub. ' + error.message + '. Try again or upload a local file.');
        } finally {
            clearTimeout(timeout);
            checking = false;
            if (checkButton) checkButton.disabled = false;
        }
    }

    if (checkButton) checkButton.addEventListener('click', check);
    if (installButton) installButton.addEventListener('click', () => {
        if (!selected || busy) return;
        if (confirm('Install RC' + selected.rev + ' from GitHub? Keep the miner powered. Mining will pause when it restarts.')) {
            installRelease(selected);
        }
    });
    check();
    setInterval(() => { if (!document.hidden) check(); }, 4 * 60 * 60 * 1000);
})();
