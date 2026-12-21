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
            assert.deepEqual(await page.locator('#pulse-lanes .hardware-rate').allTextContents(),['3.180 TH/s','2.886 TH/s']);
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
        assert.deepEqual(await page.locator('.hardware-rate, .hardware-share').allTextContents(),Array(8).fill('—'));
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
        // A five-minute share estimate can exceed hardware speed on either pool.
        const split = {...stable,realtime_hash:'6.55',speed_window_s:1211,elapsed:'1194',
            chip_stats:[550,555,547,545,545,542,554,540,526,530,558,556].map(ghs=>({ghs})),
            pool_stats1:{...stable.pool_stats1,chips:6,local_ths_5m:3.15,accepted_ths_5m:3.12},
            pool_stats3:{...stable.pool_stats3,chips:6,local_ths_5m:3.94,accepted_ths_5m:3.94}};
        async function verifyRates(rates,shares) {
            for (const section of ['#pulse-lanes','#pool-list']) {
                assert.deepEqual(await page.locator(section+' .hardware-rate').allTextContents(),rates);
                assert.deepEqual(await page.locator(section+' .hardware-share').allTextContents(),shares);
            }
        }
        await poll(split);
        await verifyRates(['3.284 TH/s','3.264 TH/s'],['50.15%','49.85%']);
        assert.match(await page.locator('#pool-list').innerText(),/50% target · 50.15% measured/);
        assert.match(await page.locator('#pool-list').innerText(),/Share estimate · 5 min · 3.15 TH\/s/);
        assert.match(await page.locator('#pool-list').innerText(),/Pool accepted · 3.12 TH\/s/);
        assert.doesNotMatch(await page.locator('#pulse-lanes').innerText(),/3.94 TH\/s/);
        await poll({...split,chip_stats:split.chip_stats.slice(0,11)});
        await verifyRates(['3.284 TH/s','—'],['—','—']);
        await poll({...split,speed_age_s:'181'});
        await verifyRates(['—','—'],['—','—']);
        assert.match(await page.locator('#pool-list').innerText(),/3.94 TH\/s/);
        await poll({...split,pool_stats1:{...split.pool_stats1,chip_mask:127}});
        await verifyRates(['—','—'],['—','—']);
        const four = {...split,chip_stats:Array.from({length:12},()=>({ghs:500.4}))};
        // Non-contiguous assignments, fractional GH/s and a one-chip pool.
        [0x555,0x82,0x228,0x800].forEach((mask,i)=>{
            four['pool'+(i+1)]='pool'+i+'.example:3333';
            four['percent'+(i+1)]=[50,15,25,10][i];
            four['pool_stats'+(i+1)]={active:1,chip_mask:mask,accepted:1,pulse_session:i+1};
        });
        await poll(four);
        await verifyRates(['3.002 TH/s','1.001 TH/s','1.501 TH/s','500.4 GH/s'],['50.00%','16.67%','25.00%','8.33%']);
        await poll({...split,pool_mode:'failover',pool_stats1:{active:0},
            pool_stats3:{...split.pool_stats3,chip_mask:4095}});
        assert.deepEqual(await page.locator('#pool-list .hardware-rate').allTextContents(),['—','6.548 TH/s']);
        assert.equal(await page.locator('.hardware-share').count(),0);
        assert.equal(await page.locator('#pulse-lanes .hardware-rate').innerText(),'6.548 TH/s');
        assert.deepEqual(errors,[]);
        console.log('Share Pulse warmup, recovery, hardware totals, allocation, expiry and failover passed');
    } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
