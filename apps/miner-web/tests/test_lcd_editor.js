// SPDX-License-Identifier: MIT
// Offline integration test of the LCD editor using the actual settings page.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {chromium} = require('playwright');

async function main() {
    const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
    try {
        const page = await browser.newPage({viewport:{width:390,height:844}});
        let layout = '4:4567', pending = '', readsBeforeCommit = 0;
        await page.route('https://nexus.test/**', async route => {
            const url = new URL(route.request().url());
            if (url.pathname === '/api/v1/lcd') {
                const {command,parameter} = route.request().postDataJSON();
                assert.equal(command,'lcd');
                if (parameter !== 'layout') {
                    assert.ok(parameter.startsWith('layout-'));
                    pending = parameter.slice(7);
                    readsBeforeCommit = 1;
                } else if (pending && readsBeforeCommit-- <= 0) {
                    layout = pending;
                    pending = '';
                }
                return route.fulfill({json:{STATUS:[{STATUS:'I',Msg:'ASC 0 set info: '+layout}]}});
            }
            if (url.pathname.startsWith('/api/')) return route.fulfill({json:{}});
            const file = path.join(__dirname,'../assets',path.basename(url.pathname));
            if (!fs.existsSync(file)) return route.fulfill({status:404});
            return route.fulfill({path:file});
        });
        await page.goto('https://nexus.test/controls.html');
        await page.getByRole('button',{name:'Preview Nexus Clock'}).click();
        assert.match(await page.locator('#lcd-preview').textContent(),/Total 6.02 TH\/s/);
        await page.locator('#lcd-pin').selectOption('6');
        await page.getByRole('button',{name:'Move up Nexus Clock'}).click();
        await page.getByRole('checkbox',{name:'Cooling',exact:true}).uncheck();
        await page.locator('#lcd-save').click();
        await page.getByText('LCD settings saved.').waitFor();
        assert.equal(layout,'6:467');
        await page.reload();
        await page.waitForFunction(() => document.querySelector('#lcd-pin').value==='6');
        assert.equal(await page.getByRole('checkbox',{name:'Cooling',exact:true}).isChecked(),false);
        assert.match(await page.locator('#lcd-preview').textContent(),/Total/);
        console.log('LCD preview, order, startup face, disable, save and reload passed.');
    } finally {
        await browser.close();
    }
}
main().catch(error => { console.error(error); process.exitCode=1; });
