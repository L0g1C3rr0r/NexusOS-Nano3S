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
        let photo = null;
        await page.route('https://nexus.test/**', async route => {
            const url = new URL(route.request().url());
            if (url.pathname === '/api/v1/wallpaper') {
                if (route.request().method()==='GET') return route.fulfill(photo ?
                    {contentType:'image/bmp', body:photo} : {status:204});
                if (route.request().method()==='PUT') {
                    const pixels=route.request().postDataBuffer();
                    assert.equal(pixels.length,240*240*3);
                    assert.deepEqual([...pixels.subarray(0,3)],[255,0,0]);
                    assert.deepEqual([...pixels.subarray(-3)],[0,0,255]);
                    const header=Buffer.alloc(54);
                    header.write('BM'); header.writeUInt32LE(54+pixels.length,2);
                    header[10]=54; header[14]=40; header[18]=240; header[22]=240;
                    header[26]=1; header[28]=24;
                    photo=Buffer.concat([header,pixels]);
                } else { assert.equal(route.request().method(),'DELETE'); photo=null; }
                return route.fulfill({json:{STATUS:[{STATUS:'I'}]}});
            }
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
        await page.getByRole('button',{name:'Preview Wallpaper',exact:true}).click();
        await page.locator('#lcd-preview img[src="/nexus-logo.png"]').waitFor();
        const png=await page.evaluate(() => {
            const c=document.createElement('canvas'); c.width=600; c.height=240;
            const ctx=c.getContext('2d');
            ctx.fillStyle='lime'; ctx.fillRect(0,0,600,240);
            ctx.fillStyle='red'; ctx.fillRect(180,0,240,120);
            ctx.fillStyle='blue'; ctx.fillRect(180,120,240,120);
            return c.toDataURL().split(',')[1];
        });
        await page.locator('#wallpaper-file').setInputFiles({name:'test.png',mimeType:'image/png',buffer:Buffer.from(png,'base64')});
        await page.getByRole('button',{name:'Apply photo'}).click();
        await page.getByText('Wallpaper saved.').waitFor();
        await page.reload();
        await page.getByRole('button',{name:'Preview Wallpaper',exact:true}).click();
        await page.waitForFunction(() => document.querySelector('#lcd-preview img')?.naturalWidth===240 &&
            document.querySelector('#lcd-preview img').src.startsWith('blob:'));
        await page.getByRole('button',{name:'Use Nexus logo'}).click();
        await page.getByText('Nexus logo restored.').waitFor();
        await page.locator('#lcd-preview img[src="/nexus-logo.png"]').waitFor();
        console.log('LCD layout, wallpaper crop, upload, saved preview and logo reset passed.');
    } finally {
        await browser.close();
    }
}
main().catch(error => { console.error(error); process.exitCode=1; });
