// SPDX-License-Identifier: MIT
// Offline browser regression for the NexusOS trend chart and tuning comparison.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {chromium} = require('playwright');

const assets = path.resolve(__dirname, '../assets');
const shotDir = process.argv[2];
const sample = {
    hwtype:'Avalon Nano3s', version:'RC10 preview', elapsed:'850', workingmode:'2',
    sys_status:'1', workingstatus:'1', power:'124', realtime_hash:'6.4', average_hash:'6.35',
    target_c:'80', clock_mhz:'475', speed_age_s:'12', reject:'2', pool_mode:'failover',
    pool1:'stratum+tcp://primary.example:3333', worker1:'primary.worker', passwd1:'x',
    rejected_percentage:'0.2', fan_status:'2110', fanr:'50', asic_status:'0', power_status:'0',
    chip_temp_c:'78', board_temp_c:'54', current_pool:'1', pool_status:'1',
    address:'stratum+tcp://us.nexus-pool.com:3333', worker:'example.worker', accepted:'120',
    pool2:'stratum+tcp://backup.example:4444', worker2:'backup.worker',
    pool_stats1:{active:1,dead:0,accepted:120,rejected:2,share_age:4},
    pool_stats2:{active:0,dead:0,accepted:0,rejected:0},
    session_phase:'accepted', share_age_s:'4', ping:'38', mac:'02:00:00:00:00:01'
};
const results = {winner:2, status:'Saved High. 6.40 TH/s during its comparison.', modes:[
    {mode:0,ths:3.4,watts:62,peak_temp_c:58,accepted:90,rejected:0},
    {mode:1,ths:4.9,watts:92,peak_temp_c:65,accepted:116,rejected:1},
    {mode:2,ths:6.4,watts:124,peak_temp_c:78,accepted:140,rejected:1}
]};

(async () => {
    const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
    try {
        for (const width of [1280,390]) {
            const page = await browser.newPage({viewport:{width, height:860}});
            const errors = [];
            page.on('pageerror', e => errors.push(e.message));
            let posted, scheduled;
            const rules = {};
            const inactive = {pool_mode:'split',pool4:'stratum+tcp://split.example:3333',
                worker4:'split.worker',passwd4:'*',percent4:100};
            await page.route('**/*', async route => {
                const url = new URL(route.request().url());
                assert.equal(url.hostname, 'nexus.test');
                if (url.pathname.startsWith('/api/')) {
                    if (url.pathname.includes('/warmup/'))
                        return route.fulfill({body:'00000000-0000-0000-0000-000000000001\n10,3.2,350,90\n50,5.5,420,110\n'});
                    if (url.pathname.endsWith('/pools/schedule')) {
                        const req = route.request();
                        if (req.method() === 'GET') return route.fulfill({json:rules});
                        scheduled = new URLSearchParams(req.postData());
                        const at = scheduled.get('at');
                        if (req.method() === 'DELETE') delete rules[at];
                        else rules[at] = {mode:'split',pools:[{url:'split.example',percent:75}]};
                        return route.fulfill({json:{result:'ok'}});
                    }
                    if (url.pathname.endsWith('/pools/inactive')) return route.fulfill({json:inactive});
                    if (url.pathname.endsWith('/pools') && route.request().method()==='POST') {
                        posted=new URLSearchParams(route.request().postData());
                        return route.fulfill({json:{result:'ok',note:'Saved'}});
                    }
                    const body = url.pathname.endsWith('dashboard') ? sample :
                        url.pathname.endsWith('tuning/results') ? results :
                        url.pathname.endsWith('timezone') ? {timezone:'America/Denver'} :
                        {STATUS:[{STATUS:'S',Msg:'Automatic'}]};
                    return route.fulfill({json:body});
                }
                const asset = path.join(assets,path.basename(url.pathname));
                if (!fs.existsSync(asset)) return route.fulfill({status:404});
                return route.fulfill({path:asset});
            });
            await page.goto('https://nexus.test/dashboard.html');
            await page.waitForFunction(() => document.querySelector('#pool-phase').textContent === 'First share accepted');
            await page.evaluate(d => {
                clearTimeout(refreshTimer);
                window.pulseFixture = {...d, elapsed:'1800', coin1:'BTC', speed_window_s:120,
                    chip_stats:Array.from({length:12}, (_,i) => ({ghs:530+i,temp_c:75+i%5,
                        mv:285+i,mhz:450.25,error_pct:1.25,nonces:100+i})),
                    pool_stats1:{active:1,chip_mask:4095,
                    pulse_session:123,accepted:100,share_trail:4,local_ths_5m:6.4}};
                NexusSharePulse.update(pulseFixture);
            },sample);
            assert.equal(await page.locator('.pulse-chip').count(),12);
            assert.deepEqual(await page.locator('.pulse-chip .chip-unit').allTextContents(), Array(12).fill('GH/s'));
            assert.ok(await page.locator('.chip-speed').evaluateAll(rows =>
                rows.every(row => row.scrollWidth <= row.clientWidth && row.innerText.includes('GH/s'))));
            assert.equal(await page.locator('.pulse-spark').count(),0);
            await page.evaluate(()=>{
                Object.assign(pulseFixture.pool_stats1,{accepted:102,share_trail:0x4a3});
                NexusSharePulse.update(pulseFixture);
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await page.locator('.pulse-chip.latest .chip-id').textContent(),'3');
            assert.equal(await page.locator('.pulse-spark').count(),2);
            const detail = page.locator('.pulse-detail:visible');
            const last = page.locator('.pulse-chip').nth(11);
            assert.equal(await last.locator('.chip-rate').textContent(),'541');
            await last.click();
            assert.deepEqual(await detail.locator('dd').allTextContents(),
                ['541 GH/s','76 °C','296 mV','450.25 MHz','1.25%','111']);
            assert.ok(await page.locator('.pulse-chip').evaluateAll(chips =>
                chips.every(chip=>chip.scrollWidth <= chip.clientWidth && chip.offsetWidth >= 40)));
            await page.evaluate(()=>{
                pulseFixture.speed_window_s += 30;
                pulseFixture.chip_stats[0].ghs = 404;
                pulseFixture.chip_stats[11].ghs = 304;
                NexusSharePulse.update(pulseFixture);
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await page.locator('.pulse-chip[data-alert]').count(),0);
            // Real Nano 3S windows 2396 and 2527 were 131 seconds apart.
            for (const age of [90,91,100,129,130]) {
                await page.evaluate(age=>{
                    pulseFixture.speed_age_s = String(age);
                    NexusSharePulse.update(pulseFixture);
                },age);
                assert.equal(await page.locator('.chip-rate').filter({hasText:'—'}).count(),0);
                assert.equal(await page.locator('.pulse-chip[data-alert]').count(),0);
                assert.match(await page.locator('#pulse-hint').textContent(),new RegExp(age+'s ago'));
            }
            await page.evaluate(()=>{
                pulseFixture.speed_window_s += 131;
                pulseFixture.speed_age_s = '3';
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await page.locator('[data-alert="watch"] .chip-id').textContent(),'1');
            assert.equal(await last.getAttribute('data-alert'),'low');
            assert.match(await detail.innerText(),/304 GH\/s[\s\S]*below the active chip median/);
            if (shotDir) {
                fs.mkdirSync(shotDir,{recursive:true});
                await page.locator('.pulse-section').screenshot({path:path.join(shotDir,'Chips-'+width+'.png'),animations:'disabled'});
            }
            await page.evaluate(()=>{
                Object.assign(pulseFixture.pool_stats1,{chip_mask:63,local_ths_5m:3.19});
                Object.assign(pulseFixture,{pool_mode:'split',percent1:50,percent2:50,coin2:'BCH',
                    pool_stats2:{active:1,chip_mask:4032,pulse_session:456,accepted:10,share_trail:12,local_ths_5m:3.23}});
                pulseFixture.chip_stats[0].ghs = 532;
                pulseFixture.chip_stats[11].ghs = 541;
                pulseFixture.speed_window_s += 30;
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await page.locator('.pulse-lane').count(),2);
            assert.equal(await page.locator('[data-slot="2"] .latest .chip-id').textContent(),'12');
            assert.match(await detail.innerText(),/Chip 12 · BCH/);
            assert.equal(await page.locator('.pulse-chip[data-alert]').count(),0);
            if (shotDir) await page.locator('.pulse-section').screenshot({path:path.join(shotDir,'Split-'+width+'.png')});
            await page.evaluate(()=>{
                pulseFixture.speed_age_s = '180';
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await last.locator('.chip-rate').textContent(),'541');
            await page.evaluate(()=>{
                pulseFixture.speed_age_s = '181';
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await last.locator('.chip-rate').textContent(),'—');
            assert.match(await detail.innerText(),/expired/);
            assert.match(await page.locator('#pulse-hint').innerText(),/expired/);
            assert.equal(await detail.locator('dd').nth(4).innerText(),'—');
            await last.press('Escape');
            assert.equal(await detail.count(),0);
            await last.press('Enter');
            assert.equal(await detail.count(),1);
            await detail.locator('button').click();
            assert.equal(await detail.count(),0);
            await page.evaluate(()=>{
                pulseFixture.speed_age_s = '1';
                pulseFixture.speed_window_s += 100;
                for (let i=1;i<=4;i++) {
                    pulseFixture['pool_stats'+i] = {active:1,chip_mask:7 << (3*(i-1)),
                        pulse_session:123+i,accepted:3,share_trail:3*i};
                    pulseFixture['percent'+i] = 25;
                }
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await page.locator('.pulse-lane').count(),4);
            assert.equal(await page.locator('[data-slot="4"] .latest .chip-rate').textContent(),'541');
            assert.equal(await page.locator('.pulse-chip[data-alert]').count(),0);
            await page.evaluate(()=>{
                delete pulseFixture.chip_stats;
                NexusSharePulse.update(pulseFixture);
            });
            assert.equal(await last.locator('.chip-rate').textContent(),'—');
            await page.evaluate(()=>NexusSharePulse.update(null));
            assert.equal(await page.locator('.pulse-chip').count(),0);
            await page.evaluate(d => {
                // Move the browser clock only for recorded fixture samples.
                const now = Date.now, end = now();
                try {
                    for (let i = 0; i <= 180; i++) {
                        Date.now = () => end - (180 - i) * 4000;
                        NexusPerformance.update({...d,elapsed:String(850+i),workingmode:i<62?'1':'2',
                            address:i<114?'stratum+tcp://previous.example:3333':d.address,
                            realtime_hash:String((i<62?4.8:6.35) + .08*Math.sin(i*.23)),
                            power:i<62?'92':'124'});
                    }
                } finally { Date.now = now; }
            },sample);
            assert.match(await page.locator('#trend-event').textContent(), /Pool switched/);
            assert.match(await page.locator('#trend-event').textContent(), /Mode changed to High/);
            await page.getByRole('button',{name:/Efficiency/}).click();
            assert.equal(await page.locator('[data-series=efficiency]').getAttribute('aria-pressed'),'true');
            await page.getByRole('button',{name:/Hashrate/}).click();
            await page.locator('#trend-range').selectOption('1');
            assert.match(await page.locator('#performance-chart').getAttribute('aria-label'), /over 1 minute\./);
            assert.equal(await page.locator('#trend-event').textContent(), 'History from this dashboard session');
            await page.locator('#trend-range').selectOption('5');
            assert.match(await page.locator('#trend-event').textContent(), /Pool switched/);
            assert.doesNotMatch(await page.locator('#trend-event').textContent(), /Mode changed/);
            await page.locator('#trend-range').selectOption('15');
            assert.match(await page.locator('#trend-event').textContent(), /Mode changed to High/);
            if (shotDir) {
                fs.mkdirSync(shotDir,{recursive:true});
                await page.screenshot({path:path.join(shotDir,'Dashboard-'+width+'.png')});
            }
            await page.evaluate(d=>renderPoolList({...d,pool_stats1:{...d.pool_stats1,active:0},
                pool_stats2:{...d.pool_stats2,active:1}}),sample);
            assert.match(await page.locator('.pool-line').nth(1).innerText(),/Failover[\s\S]*Active/);
            await page.evaluate(() => {
                const record = {lifetime_best:1234567890123, pool1:'stratum+tcp://a:3333',
                    pool_stats1:{active:1,session_best:9876543210,share_difficulty:2048}};
                renderPoolList(record);
            });
            assert.equal(await page.locator('#lifetime-best').innerText(),'1.23 T');
            assert.equal(await page.locator('#lifetime-best').getAttribute('title'),'1234567890123');
            assert.match(await page.locator('#pool-list').innerText(),/Session best · 9\.88 G/);
            assert.match(await page.locator('#pool-list').innerText(),/Share difficulty · 2,048/);
            const boundaryLabels = await page.evaluate(() => {
                const cell = document.createElement('span');
                return [500, 1000, 1e6, 999999999, 1e9, 1e12, 1e15, 0, null].map(value => {
                    showBestDifficulty(cell, value);
                    return cell.textContent;
                });
            });
            assert.deepEqual(boundaryLabels,['500','1 k','1 M','1 G','1 G','1 T','1 P','—','—']);
            await page.evaluate(d=>{
                const state={...d,pool_mode:'split'};
                [40,30,20,10].forEach((percent,i)=>{
                    const n=i+1;
                    state['pool'+n]='stratum+tcp://pool'+n+'.example:3333';
                    state['percent'+n]=percent;
                    state['pool_stats'+n]={active:1,chips:[5,4,2,1][i],accepted:40-i*8,rejected:0,share_age:3+i};
                });
                renderPoolList(state);
            },sample);
            const pools=page.locator('#pool-list');
            assert.equal(await pools.locator('.pool-line').count(),4);
            assert.match(await pools.innerText(),/10%[\s\S]*1 chip\b/);
            if (shotDir) await pools.screenshot({path:path.join(shotDir,'Split-pools-'+width+'.png')});
            await page.evaluate(d=>renderPoolList({...d,pool_mode:'split',
                pool1:'stratum2+tcp://solo-btc.example:5555/testkey',pool2:'stratum+tcp://solo-bch.example:4444',
                percent1:50,percent2:50,
                pool_stats1:{active:1,chips:6,local_ths_5m:3.11,accepted_ths_5m:2.98,share_difficulty:8192,accepted:41,rejected:0,share_age:11},
                pool_stats2:{active:1,chips:6,local_ths_5m:3.03,accepted_ths_5m:3.16,share_difficulty:4096,accepted:83,rejected:1,share_age:3}
            }),sample);
            const btc=pools.locator('.pool-line').nth(0), bch=pools.locator('.pool-line').nth(1);
            assert.match(await btc.innerText(),/V2 · Noise · solo-btc.example:5555/);
            assert.doesNotMatch(await btc.innerText(),/testkey/);
            assert.match(await bch.innerText(),/V1 · solo-bch/);
            assert.match(await btc.innerText(),/3.11 TH\/s/);
            assert.match(await btc.innerText(),/Pool accepted · 2.98 TH\/s/);
            assert.match(await bch.innerText(),/Share difficulty · 4,096/);
            assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth + 1));
            if (shotDir) await pools.screenshot({path:path.join(shotDir,'BTC-BCH-'+width+'.png')});
            await page.evaluate(() => NexusPerformance.update(null));
            assert.equal(await page.locator('[data-series=hash] strong').textContent(),'—');
            await page.evaluate(d => {
                const original = Date.now, base=original();
                try {
                    for (let i=0; i<=60; i++) {
                        Date.now=()=>base+i*1000;
                        NexusPerformance.update({...d,fanr:'100',chip_temp_c:'83',target_c:'80'});
                    }
                } finally { Date.now=original; }
            },sample);
            assert.match(await page.locator('#cool-warning').textContent(),/above target/);
            await page.evaluate(()=>NexusPerformance.update(null));
            assert.equal(await page.locator('#cool-warning').textContent(),'');
            await page.locator('#warmup summary').click();
            await page.waitForFunction(()=>document.querySelector('#warm-state').textContent.includes('Previous boot'));
            await page.locator('#warm-metric').selectOption('3');
            await page.locator('#cooling-history summary').click();
            await page.waitForFunction(()=>document.querySelector('#cool-key').textContent.includes('Fan duty'));
            assert.match(await page.locator('#cool-key').textContent(),/Fan duty/);
            await page.goto('https://nexus.test/pools.html');
            await page.waitForFunction(()=>document.forms.cgpoolform.worker1.value==='primary.worker');
            const mode=page.locator('[name=mode]');
            await mode.selectOption('split');
            await page.waitForFunction(()=>document.forms.cgpoolform.worker4.value==='split.worker');
            assert.equal(await page.locator('[name=worker1]').inputValue(),'');
            await page.locator('[name=percent4]').fill('99');
            const dialog=page.waitForEvent('dialog').then(async d=>{assert.match(d.message(),/100%/);await d.accept();});
            await page.getByRole('button',{name:'Save pools'}).click(); await dialog;
            assert.equal(posted,undefined);
            await page.locator('[name=percent4]').fill('75');
            await page.locator('[name=pool2]').fill('stratum+tcp://split2.example:3333');
            await page.locator('[name=worker2]').fill('second.worker');
            await page.locator('[name=passwd2]').fill('x');
            await page.locator('[name=percent2]').fill('25');
            await page.locator('[name=protocol2]').selectOption('v2');
            assert.ok(await page.locator('[name=passwd2]').isHidden());
            await page.locator('[name=authority2]').fill('9bZBweHhn6px2Quf1hADVUTrWxX65vtRBweWHP66kfkKGFTQRHs');
            assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth <= innerWidth + 1));
            if (shotDir) await page.locator('form[name=cgpoolform]').screenshot({path:path.join(shotDir,'Mixed-'+width+'.png')});
            await page.locator('#schedule-time').fill('20:00');
            await page.locator('#schedule-save').click();
            await page.getByRole('button',{name:'Remove 20:00 switch'}).waitFor();
            const savedRule=scheduled;
            assert.equal(scheduled.get('at'),'20:00');
            assert.equal(scheduled.get('percent2'),'25');
            assert.equal(scheduled.get('percent4'),'75');
            assert.equal(posted,undefined);
            await page.getByRole('button',{name:'Remove 20:00 switch'}).click();
            await page.waitForFunction(()=>document.querySelector('#schedule-list').textContent.includes('No daily switches'));
            await page.getByRole('button',{name:'Save pools'}).click();
            await page.waitForFunction(()=>document.querySelector('.pool-result').textContent==='Saved');
            assert.equal(posted.get('mode'),'split');
            for (const data of [posted,savedRule]) {
                assert.equal(data.get('protocol2'),'v2');
                assert.equal(data.get('protocol4'),'v1');
                assert.equal(data.get('authority2'),'9bZBweHhn6px2Quf1hADVUTrWxX65vtRBweWHP66kfkKGFTQRHs');
                assert.equal(data.has('passwd2'),false);
            }
            assert.equal(posted.get('pool2'),'split2.example');
            assert.equal(posted.get('port2'),'3333');
            assert.equal(posted.get('percent4'),'75'); assert.equal(posted.get('percent2'),'25');
            assert.equal(posted.get('worker1'),'');
            await mode.selectOption('failover');
            assert.equal(await page.locator('[name=worker1]').inputValue(),'primary.worker');
            assert.ok(await page.locator('.pool-panel4').isHidden());
            await page.goto('https://nexus.test/controls.html#tuning');
            await page.waitForSelector('.nx-winning-mode');
            assert.match(await page.locator('.nx-winning-mode').textContent(),/High · Selected6.40124.019.4781 \/ 141/);
            assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1));
            if (shotDir && width === 1280)
                await page.locator('#tuning').screenshot({path:path.join(shotDir,'Tuning-comparison.png')});
            assert.deepEqual(errors, []);
            await page.close();
        }
        console.log('Dashboard chart ranges, session data, mode comparison and responsive layouts passed.');
    } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
