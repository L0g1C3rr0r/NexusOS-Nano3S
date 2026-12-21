// SPDX-License-Identifier: MIT
// Offline regression for dashboard retries, stale readings and warmup.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {chromium} = require('playwright');
const assets = path.resolve(__dirname, '../assets');
const sample = {
    hwtype:'Avalon Nano3s', version:'RC23', sys_status:'1', workingstatus:'1',
    elapsed:'670', workingmode:'2', speed_age_s:'0', speed_window_s:687,
    chip_temp_c:'80', pool_mode:'split', coin1:'BTC', coin3:'BCH', percent1:50, percent3:50,
    pool1:'primary.example:3333', pool3:'split.example:3334',
    pool_stats1:{active:1,chip_mask:63,pulse_session:1,accepted:300,share_trail:3},
    pool_stats3:{active:1,chip_mask:4032,pulse_session:2,accepted:339,share_trail:9},
    chip_stats:Array.from({length:12}, (_,i) => ({ghs:i===8?406:i===9?360:530,temp_c:75,error_pct:3}))
};

(async () => {
    const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
    try {
        const page = await browser.newPage();
        const errors = [];
        page.on('pageerror', e => errors.push(e.message));
        let reply = null;
        await page.route('**/*', route => {
            const url = new URL(route.request().url());
            assert.equal(url.hostname,'nexus.test');
            if (url.pathname.endsWith('/dashboard')) return reply ? route.fulfill({json:reply}) : route.abort();
            if (url.pathname.startsWith('/api/')) return route.fulfill({json:{}});
            const file = path.join(assets,path.basename(url.pathname));
            return fs.existsSync(file) ? route.fulfill({path:file}) : route.fulfill({status:404});
        });
        await page.clock.install({time:new Date('2026-01-01T00:00:00Z')});
        await page.clock.pauseAt(new Date('2026-01-01T00:00:10Z'));
        async function settle() {
            await page.waitForFunction(()=>!dashboardPending, null, {polling:10,timeout:3000});
            await page.evaluate(()=>clearTimeout(refreshTimer));
        }
        async function poll(data) {
            reply = data;
            await page.evaluate(()=>updateDashboard());
            await settle();
        }
        const chips = page.locator('.pulse-chip');
        const alerts = page.locator('.pulse-chip[data-alert]');
        const hint = page.locator('#pulse-hint');
        await page.goto('https://nexus.test/dashboard.html');
        await settle();
        assert.equal(await chips.count(),0);
        await poll(sample);
        await poll({...sample,elapsed:'801',speed_window_s:818});
        assert.equal(await alerts.count(),0);
        assert.match(await hint.textContent(),/Warming up/);
        await poll({...sample,elapsed:'900',speed_window_s:818,speed_age_s:'99'});
        await poll({...sample,elapsed:'932',speed_window_s:949});
        assert.equal(await alerts.count(),0);
        assert.doesNotMatch(await hint.textContent(),/Warming up/);
        const stable = {...sample,elapsed:'1063',speed_window_s:1080};
        await poll(stable);
        assert.equal(await alerts.count(),2);
        await chips.nth(8).evaluate(button=>button.click());
        const missing = {...stable,pool_stats1:{...stable.pool_stats1,chip_mask:0},
            pool_stats3:{...stable.pool_stats3,chip_mask:0}};
        for (const gap of [null,{},missing]) {
            await poll(gap);
            assert.equal(await page.locator('.pulse-lane').count(),2);
            assert.match(await hint.textContent(),/Reconnecting/);
            assert.match(await page.locator('.pulse-detail:not([hidden])').textContent(),/406 GH\/s/);
        }
        await poll({...stable,pool_stats1:{...stable.pool_stats1,accepted:305}});
        await page.clock.fastForward(21000);
        assert.equal(await chips.count(),12);
        assert.equal(await page.locator('.pulse-spark').count(),0);
        assert.equal(await chips.nth(8).getAttribute('aria-expanded'),'true');
        assert.doesNotMatch(await hint.textContent(),/Reconnecting/);
        await poll({...stable,speed_age_s:'179'});
        await poll(null);
        await page.clock.fastForward(3000);
        assert.equal(await chips.nth(8).locator('.chip-rate').textContent(),'—');
        await poll(null);
        await page.clock.fastForward(17000);
        assert.equal(await chips.count(),0);
        await poll(stable);
        assert.equal(await chips.count(),12);
        await poll({...missing,sys_status:'3'});
        assert.equal(await chips.count(),0);
        await poll(stable);
        await poll({...missing,pool1:'different.example:3333'});
        assert.equal(await chips.count(),0);
        assert.deepEqual(errors,[]);
        console.log('Share Pulse warmup, retries, recovery, expiry and session changes passed');
    } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
