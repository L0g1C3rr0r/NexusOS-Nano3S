// SPDX-License-Identifier: MIT
// Exercise the actual flasher and dashboard offline. No device receives an image.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { chromium } = require('playwright');

(async () => {
    const browser = await chromium.launch({executablePath: process.env.CHROMIUM_PATH});
    try {
        const page = await browser.newPage();
        const repo = 'L0g1C3rr0r/NexusOS-Nano3S';
        const name = 'NexusOS-Nano3S-RC12.aup';
        const ready = {tag_name: 'rc12', draft: false, prerelease: false,
            body: '<button>example changelog</button>', assets: [{name, state: 'uploaded',
                browser_download_url: 'https://github.com/' + repo + '/releases/download/rc12/' + name,
                size: 34000000, digest: 'sha256:' + 'a'.repeat(64)}]};
        let release = ready, newest = null, offline = false, installs = 0, consent = false;
        const errors = [];
        page.on('pageerror', e => errors.push(e.message));
        page.on('dialog', dialog => dialog.type() === 'confirm' && !consent ?
            dialog.dismiss() : dialog.accept());
        await page.route('**/*', route => {
            const url = new URL(route.request().url());
            if (url.host === 'api.github.com') {
                if (offline) return route.abort();
                if (url.pathname === '/repos/' + repo + '/releases') {
                    return route.fulfill({json: [newest, release].filter(Boolean),
                        headers: {'access-control-allow-origin': '*'}});
                }
                assert.equal(url.pathname, '/repos/' + repo + '/releases/latest');
                return route.fulfill({status: release ? 200 : 404, json: release || {},
                    headers: {'access-control-allow-origin': '*'}});
            }
            assert.equal(url.host, 'nexus.test');
            if (url.pathname === '/api/v1/upgrade' && url.searchParams.has('github_install')) {
                assert.equal(route.request().method(), 'POST');
                assert.equal(url.searchParams.get('rev'), '12');
                assert.equal(url.searchParams.get('sha256'), 'a'.repeat(64));
                assert.equal(url.searchParams.get('size'), '34000000');
                installs++;
                return route.fulfill({status: 502, json: {STATUS: [{Msg:'Incomplete GitHub download'}]}});
            }
            if (url.pathname.startsWith('/api/')) return route.fulfill({json: {}});
            const file = path.join(__dirname, '../assets', path.basename(url.pathname));
            if (!fs.existsSync(file)) return route.fulfill({status: 404, body: ''});
            if (path.basename(file) === 'github-updates.js') {
                return route.fulfill({contentType: 'application/javascript',
                    body: fs.readFileSync(file, 'utf8').replace('@NEXUS_REVISION@', '11')});
            }
            return route.fulfill({path: file});
        });
        await page.goto('https://nexus.test/dashboard.html');
        await page.locator('#github-notice').waitFor({state:'visible'});
        await page.locator('#github-notice').click();
        const install = page.locator('#github-install');
        await install.waitFor({state:'visible'});
        assert.equal(await page.locator('#github-installed').textContent(), 'RC11');
        assert.equal(await page.locator('#github-published').textContent(), 'RC12');
        assert.match(await page.locator('#github-state').textContent(), /Update RC12 available/);
        assert.equal(await page.locator('#github-notes').textContent(), ready.body);
        assert.equal(await page.locator('#github-notes button').count(), 0);
        if (process.argv[2]) {
            release = {...ready, body:'Example release notes\n• Improved temperature history on the dashboard.\n• Updated the pool connection status display.'};
            await page.locator('#github-check').click();
            await page.locator('#github-notes').filter({hasText:'Example release notes'}).waitFor();
            await page.locator('.nx-main').screenshot({path:process.argv[2]});
            release = ready;
        }
        await install.click();
        assert.equal(installs, 0);
        consent = true;
        await install.click();
        await page.getByText('Upgrade failed', {exact:true}).waitFor();
        assert.equal(installs, 1);
        for (const [value, message] of [
            [null, 'No regular firmware'], [{...ready, prerelease:true}, 'No compatible'],
            [{...ready, tag_name:'rc11'}, 'up to date'], [{...ready, assets:[]}, 'no compatible OTA'],
            [{...ready, assets:[{...ready.assets[0], digest:null}]}, 'no compatible OTA']
        ]) {
            release = value;
            await page.locator('#github-check').click();
            await page.locator('#github-state').filter({hasText: message}).waitFor();
            assert.equal(await install.isVisible(), false);
        }
        newest = {...ready, tag_name:'rc13', prerelease:true};
        release = {...ready, tag_name:'rc11'};
        await page.locator('#github-check').click();
        await page.getByText('Miner up to date.', {exact:true}).waitFor();
        assert.equal(await page.locator('#github-published').textContent(), 'RC13 (prerelease)');
        offline = true;
        await page.locator('#github-check').click();
        await page.getByText('Could not verify', {exact:true}).waitFor();
        assert.equal(await page.locator('#github-installed').textContent(), 'RC11');
        assert.equal(await install.isVisible(), false);
        assert.equal(await page.getByRole('button', {name:'Upload firmware'}).isVisible(), true);
        assert.deepEqual(errors, []);
        console.log('Dashboard notice, changelog, confirmation, install request and release filters passed.');
    } finally {
        await browser.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
