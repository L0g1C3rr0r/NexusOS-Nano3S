const assert = require('assert');
const fs = require('fs');
const path = require('path');
const vm = require('vm');

(async () => {
    const page = fs.readFileSync(path.join(__dirname, '../assets/controls.html'), 'utf8');
    const script = page.match(/<script>([\s\S]*?)<\/script>/)[1];
    const elements = Object.fromEntries(['tuneStart','tuneCancel','tuneRead','tuneStatus','modeApply','modeStatus','mode','ledModeApply','ledModeStatus','ledMode','ledApply','ledStatus','effect','color','brightness','oldPassword','newPassword','confirmPassword','passwordApply','passwordStatus'].map(id => [id, {value:'', textContent:'', disabled:false, addEventListener(_, fn) { this.click=fn; }}]));
    for (const id of ['zone', 'currentZone', 'zoneApply', 'fanPercent', 'fanAuto', 'fanApply', 'fanStatus', 'fanLive', 'fanTarget', 'fanTargetApply', 'runningMode']) {
        elements[id] = {addEventListener(_, fn) { this.click = fn; }};
    }
    const calls=[], zoneCalls=[], fanCalls=[];
    let minerZone='Etc/UTC';
    let fanSetting='Automatic';
    let refuseFan=false;
    let reply = {ok:true, json:async()=>({STATUS:[{STATUS:'S', Msg:'accepted'}]})};
    const context = {document:{getElementById:id=>elements[id], hidden:true, addEventListener(){}},
        clearTimeout(){}, setTimeout(fn, delay){ if (delay === 500) fn(); }, location:{protocol:'https:'}, TextEncoder, URLSearchParams,
        fetch:async(url, init)=>{
            if (url === '/api/v1/dashboard')
                return {ok:true,json:async()=>({workingmode:"2", fanr:"60", fan_status:"2490", chip_temp_c:"81"})};
            if (url === '/api/v1/fan') {
                const arg=JSON.parse(init.body).parameter;
                fanCalls.push(arg);
                if (arg !== 'get' && !refuseFan)
                    fanSetting = arg === 'auto' ? 'Automatic' : arg.startsWith('target-') ?
                        'Automatic target ' + arg.slice(7) + ' C' : 'Manual minimum ' + arg + '%';
                return {ok:true,json:async()=>({STATUS:[{STATUS:'I',Msg:'ASC 0 set info: '+fanSetting}]})};
            }
            if (url === '/api/v1/timezone') {
                zoneCalls.push(init.method || 'GET');
                if (init.method === 'POST') {
                    minerZone = init.body.get('timezone');
                    return {ok:true,json:async()=>({result:'ok',timezone:minerZone})};
                }
                return {ok:true,json:async()=>({timezone:minerZone})};
            }
            calls.push([url, JSON.parse(init.body)]); return reply;
        }};
    vm.runInNewContext(script, context);
    assert.equal(calls.length, 0, 'loading the page must not change settings');
    assert.deepEqual(zoneCalls, ['GET']);
    elements.zone.value = 'America/Denver';
    await elements.zoneApply.click();
    assert.deepEqual(zoneCalls, ['GET', 'POST', 'GET']);
    assert.equal(elements.currentZone.textContent, 'Current time zone: America/Denver');
    assert.equal(elements.runningMode.textContent, 'Current mode: High');
    assert.deepEqual(fanCalls, ['get']);
    elements.fanPercent.value='101';
    await elements.fanApply.click();
    elements.fanPercent.value='75';
    await elements.fanApply.click();
    await elements.fanAuto.click();
    assert.deepEqual(fanCalls, ['get','75','get','auto','get']);
    assert.match(elements.fanLive.textContent, /60%.*2490 RPM.*81°C/);
    elements.fanTarget.value='80';
    await elements.fanTargetApply.click();
    assert.equal(elements.fanStatus.textContent, 'Automatic target 80°C');
    refuseFan=true;
    await elements.fanAuto.click();
    assert.match(elements.fanStatus.textContent, /Change unconfirmed/);
    elements.mode.value='2'; await elements.modeApply.click();
    assert.deepStrictEqual(JSON.parse(JSON.stringify(calls[0])), ['/api/v1/mode',{command:'workmode',parameter:'2'}]);
    assert.equal(elements.modeStatus.textContent, 'accepted');
    elements.effect.value='3'; elements.color.value='#12abef'; elements.brightness.value='70';
    reply={ok:true,json:async()=>({STATUS:[{STATUS:'I',Msg:'not in (day)mode now'}]})};
    await elements.ledApply.click();
    assert.deepStrictEqual(JSON.parse(JSON.stringify(calls[1])), ['/api/v1/led',{command:'ledset',parameter:'3-70-100-18-171-239'}]);
    assert.match(elements.ledStatus.textContent, /not in/);
    elements.brightness.value='101'; await elements.ledApply.click();
    assert.equal(calls.length, 2, 'invalid brightness must not send a request');
    elements.ledMode.value='1'; await elements.ledModeApply.click();
    assert.deepStrictEqual(JSON.parse(JSON.stringify(calls[2])), ['/api/v1/led',{command:'ledmode',parameter:'1'}]);
    reply={ok:false,json:async()=>({STATUS:[{STATUS:'E',Msg:'denied'}]})};
    await elements.modeApply.click(); assert.equal(elements.modeStatus.textContent, 'denied');
    elements.oldPassword.value='admin';elements.newPassword.value='unique-password-123';elements.confirmPassword.value='unique-password-123';
    reply={ok:true,json:async()=>({STATUS:[{STATUS:'I',Msg:'ASC 0 set info: new password success set.'}]})};
    await elements.passwordApply.click();
    assert.deepStrictEqual(JSON.parse(JSON.stringify(calls[4])), ['/api/v1/password',{command:'password',parameter:'admin,unique-password-123'}]);
    assert.equal(elements.newPassword.value,'');assert.match(elements.passwordStatus.textContent,/Sign in again/);
    elements.oldPassword.value='admin';elements.newPassword.value='unique-password-123';elements.confirmPassword.value='mismatch';
    await elements.passwordApply.click();assert.equal(calls.length,5);
    elements.confirmPassword.value='unique-password-123';context.location.protocol='http:';
    await elements.passwordApply.click();assert.equal(calls.length,5);
    assert.match(elements.passwordStatus.textContent,/HTTPS/);
    context.location.protocol='https:';reply={ok:false,json:async()=>({STATUS:[{STATUS:'E',Msg:'denied'}]})};
    await elements.passwordApply.click();assert.equal(elements.oldPassword.value,'');assert.equal(elements.newPassword.value,'');
    assert.match(elements.passwordStatus.textContent,/not confirmed/);
    reply={ok:true,json:async()=>({STATUS:[{STATUS:'I',Msg:'ASC 0 set info: Measuring mode 1'}]})};
    calls.length=0;
    await elements.tuneStart.click();
    assert.deepStrictEqual(calls.map(call=>call[1].parameter),['start','get']);
    assert.equal(elements.tuneStatus.textContent,'Measuring mode 1');
    await elements.tuneCancel.click();
    assert.deepStrictEqual(calls.slice(2).map(call=>call[1].parameter),['cancel','get']);
    console.log('Nexus controls tests passed');
})().catch(err=>{console.error(err);process.exitCode=1;});
