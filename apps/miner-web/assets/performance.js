// SPDX-License-Identifier: MIT
const NexusPerformance = (() => {
    const chart = document.getElementById('performance-chart');
    const range = document.getElementById('trend-range');
    const note = document.getElementById('trend-event');
    const buttons = [...document.querySelectorAll('[data-series]')];
    const units = {hash: 'TH/s', power: 'W', efficiency: 'J/TH', temp: '°C'};
    const modes = ['Low', 'Medium', 'High'];
    const samples = [];
    const events = [];
    let series = 'hash', lastPool = '', lastMode = '', lastUptime = null;
    const limit = 15 * 60000;
    const number = value => value == null || String(value).trim() === '' || !Number.isFinite(Number(value)) ? null : Number(value);
    const timeLabel = t => new Date(t).toLocaleTimeString([], {
        hour:'2-digit', minute:'2-digit', second:range.value === '1' ? '2-digit' : undefined
    });

    function draw() {
        const width = Math.floor(chart.clientWidth);
        if (!width) return;
        const height = 160, scale = Math.min(window.devicePixelRatio || 1, 2);
        if (chart.width !== Math.round(width * scale) || chart.height !== Math.round(height * scale)) {
            chart.width = Math.round(width * scale);
            chart.height = Math.round(height * scale);
        }
        const g = chart.getContext('2d');
        g.setTransform(scale, 0, 0, scale, 0, 0);
        g.clearRect(0, 0, width, height);
        const end = Date.now(), start = end - Number(range.value) * 60000;
        const left = 43, right = width - 8, top = 12, bottom = height - 24;
        const visible = samples.filter(p => p.t >= start);
        const values = visible.map(p => p[series]).filter(v => v != null);
        const max = Math.max(1, ...values), min = Math.min(max, ...values);
        const pad = Math.max((max - min) * 0.1, max * 0.04, 0.1);
        const low = Math.min(0, min) < 0 ? min - pad : Math.max(0, min - pad);
        const high = max + pad;
        const x = t => left + (t - start) / (end - start) * (right - left);
        const y = v => bottom - (v - low) / (high - low) * (bottom - top);
        g.font = '11px system-ui';
        g.fillStyle = '#a8b9cd';
        for (let i = 0; i <= 2; i++) {
            const v = low + (high - low) * i / 2;
            g.strokeStyle = '#29394b';
            g.beginPath(); g.moveTo(left, y(v)); g.lineTo(right, y(v)); g.stroke();
            if (values.length) g.fillText(v.toFixed(max < 20 ? 2 : 1), 2, y(v) + 3);
        }
        g.fillText(timeLabel(start), left, height - 5);
        g.fillText(timeLabel(end), right - g.measureText(timeLabel(end)).width, height - 5);
        const marks = events.filter(e => e.t >= start);
        g.setLineDash([3, 4]);
        g.strokeStyle = '#e9b967';
        for (const e of marks) {
            g.beginPath(); g.moveTo(x(e.t), top); g.lineTo(x(e.t), bottom); g.stroke();
        }
        g.setLineDash([]);
        g.strokeStyle = '#7ce5da'; g.lineWidth = 2;
        g.beginPath();
        let previous = null;
        for (const p of visible) {
            if (p[series] == null) { previous = null; continue; }
            if (previous == null || p.t - previous > 5000) g.moveTo(x(p.t), y(p[series]));
            else g.lineTo(x(p.t), y(p[series]));
            previous = p.t;
        }
        g.stroke();
        g.lineWidth = 1;
        if (values.length && visible.at(-1)[series] != null) {
            const p = visible.at(-1);
            g.beginPath(); g.arc(x(p.t), y(p[series]), 2.5, 0, Math.PI * 2);
            g.fillStyle = '#7ce5da'; g.fill();
        }
        note.textContent = marks.length
            ? marks.slice(-3).map(e => timeLabel(e.t) + ' · ' + e.label).join('   /   ')
            : 'History from this dashboard session';
        chart.setAttribute('aria-label', units[series] + ' history over ' +
            range.selectedOptions[0].textContent + '. ' + note.textContent);
    }

    // Plot immutable snapshots so hidden panels can be opened after sampling.
    const cooling = document.getElementById('cooling-history');
    const warmup = document.getElementById('warmup');
    const warmMetric = document.getElementById('warm-metric');
    let boots = [[], []], loadedAt = 0, loading = false;
    let hotSince = null, previousTarget = null;
    function plot(id, traces, start, end, gap, unit) {
        const canvas = document.getElementById(id);
        const width = Math.floor(canvas.clientWidth);
        if (!width) return;
        const height = 145, scale = Math.min(window.devicePixelRatio || 1, 2);
        canvas.width = Math.round(width * scale);
        canvas.height = height * scale;
        canvas.style.height = height + 'px';
        const g = canvas.getContext('2d');
        g.setTransform(scale, 0, 0, scale, 0, 0);
        const vals = traces.flatMap(line => line.points.map(p => p[1])).filter(Number.isFinite);
        if (!vals.length) return;
        const lo = Math.min(...vals), hi = Math.max(lo + 1,...vals);
        const x = v => 46 + (width - 54) * (v - start) / (end - start);
        const y = v => 12 + 102 * (hi - v) / (hi - lo);
        g.font = '11px system-ui'; g.fillStyle = '#a8b9cd';
        for (const v of [lo,(hi+lo)/2,hi]) {
            g.fillText(v.toFixed(hi < 20 ? 1 : 0),2,y(v)+3);
            g.strokeStyle = '#29394b'; g.beginPath(); g.moveTo(45,y(v)); g.lineTo(width-8,y(v)); g.stroke();
        }
        g.fillText(unit === 'boot' ? '0 min' : timeLabel(start), 45, 138);
        const label = unit === 'boot' ? '25 min' : timeLabel(end);
        g.fillText(label,width-8-g.measureText(label).width,138);
        for (const line of traces) {
            g.strokeStyle = g.fillStyle = line.color;
            g.beginPath(); let last = null;
            for (const [t,v] of line.points) {
                if (!Number.isFinite(v)) { last = null; continue; }
                if (last === null || t-last > gap) { g.moveTo(x(t),y(v)); g.fillRect(x(t),y(v),2,2); }
                else g.lineTo(x(t),y(v));
                last=t;
            }
            g.lineWidth=2; g.stroke();
        }
    }
    function drawCooling() {
        if (!cooling.open) return;
        const end=Date.now(), start=end-Number(range.value)*60000;
        const points=samples.filter(p => p.t >= start);
        plot('cool-history',[['temp','#7ce5da'],['target','#e9b967'],['duty','#a79cf7']].map(([key,color]) =>
            ({color,points:points.map(p=>[p.t,p[key]])})),start,end,5000,'time');
        document.getElementById('cool-key').textContent =
            'Teal · Hottest ASIC　 Amber · Target　 Violet · Fan duty';
    }
    function drawBoots() {
        if (!warmup.open) return;
        const k = Number(warmMetric.value);
        plot('warm-chart',boots.map((rows,i)=>({color:i?'#a79cf7':'#7ce5da',
            points:rows.map(row=>[row[0],row[k]>=0?row[k]:null])})),0,1500,90,'boot');
    }
    async function loadBoots() {
        if (!warmup.open || loading || Date.now()-loadedAt < 30000) { drawBoots(); return; }
        loading=true;
        const state=document.getElementById('warm-state');
        try {
            boots = await Promise.all(['current','previous'].map(async key=>{
                const r=await fetch('/api/v1/warmup/'+key,{cache:'no-store'});
                if (!r.ok) throw Error();
                const lines=(await r.text()).trim().split(/\r?\n/);
                if (lines[0] && !/^[a-f0-9-]{36}$/.test(lines[0])) throw Error();
                return lines.slice(1).map(row=>row.split(',').map(Number))
                    .filter(row=>row.length===4 && row.every(Number.isFinite));
            }));
            state.textContent = [boots[0].length?'Teal · Current boot':'Awaiting current boot samples',
                boots[1].length?'Violet · Previous boot':'No previous boot recorded'].join(' / ');
            loadedAt=Date.now(); drawBoots();
        } catch { loadedAt=Date.now(); state.textContent='Boot history unavailable'; }
        finally { loading=false; }
    }
    cooling.addEventListener('toggle',drawCooling);
    warmup.addEventListener('toggle',loadBoots);
    warmMetric.addEventListener('change',drawBoots);
    function update(d) {
        const t = Date.now(), valid = Boolean(d?.hwtype);
        const rate = number(d?.realtime_hash), power = number(d?.power);
        const p = {t, hash: rate, power, efficiency: rate > 0 && power > 0 ? power / rate : null, temp: number(d?.chip_temp_c)};
        p.duty = number(d?.fanr);
        p.target = number(d?.target_c);
        const gap = samples.length ? t - samples.at(-1).t : 0;
        if (!valid || gap > 5000 || gap < 0 || previousTarget !== p.target ||
                p.temp == null || p.target == null || p.duty !== 100 || p.temp <= p.target)
            hotSince = null;
        if (valid && p.temp != null && p.target != null && p.duty === 100 && p.temp > p.target && hotSince == null)
            hotSince = t;
        previousTarget=p.target;
        document.getElementById('cool-warning').textContent = hotSince != null && t-hotSince >= 60000 ?
            'Fan at 100% for a minute and the hottest ASIC is still above target.' : '';
        document.getElementById('fan-duty').textContent=p.duty==null?'—':p.duty+'%';
        document.getElementById('fan-bar').style.width=(p.duty==null?0:Math.min(100,Math.max(0,p.duty)))+'%';
        const clock=number(d?.clock_mhz), speedAge=number(d?.speed_age_s);
        document.getElementById('speed-reading').textContent=(clock>0?clock+' MHz · ':'')+
            (speedAge==null?'Waiting for ASIC speed measurement':'ASIC speed measured '+speedAge+'s ago');
        if (samples.length && t < samples.at(-1).t) {
            samples.length = 0; events.length = 0;
            lastPool = ''; lastMode = ''; lastUptime = null;
        }
        const uptime = number(d?.elapsed);
        if (valid) {
            if (uptime != null && lastUptime != null && uptime < lastUptime) {
                events.push({t, label:'Miner restarted'});
                lastPool = ''; lastMode = '';
            }
            lastUptime = uptime;
            const pool = d.pool_status === '1' ? JSON.stringify([d.address, d.worker]) : '';
            if (pool && lastPool && pool !== lastPool) events.push({t, label:'Pool switched'});
            if (pool) lastPool = pool;
            const mode = modes[d.workingmode];
            if (mode && lastMode && mode !== lastMode) events.push({t, label:'Mode changed to ' + mode});
            if (mode) lastMode = mode;
        }
        samples.push(p);
        while (samples.length && (samples[0].t < t - limit || samples.length > 1200)) samples.shift();
        while (events.length && (events[0].t < t - limit || events.length > 1200)) events.shift();
        for (const b of buttons) {
            const k = b.dataset.series;
            b.querySelector('strong').textContent = p[k] == null ? '—' : p[k].toFixed(k === 'hash' ? 2 : k === 'efficiency' ? 1 : 0);
        }
        const phase = {connecting:'Connecting', authorized:'Worker authorized', accepted:'First share accepted',
            disconnected:'Waiting for connection', unconfigured:'No pool configured'};
        document.getElementById('pool-phase').textContent = phase[d?.session_phase] || 'Waiting for pool data';
        const age = number(d?.share_age_s);
        document.getElementById('pool-share-age').textContent = d?.session_phase === 'accepted' && age != null && age >= 0
            ? age < 60 ? Math.floor(age) + 's ago' : Math.floor(age / 60) + 'm ago' : '—';
        draw();
        drawCooling();
        if (warmup.open && !loading && t-loadedAt >= 30000) loadBoots();
    }

    for (const b of buttons) b.addEventListener('click', () => {
        series = b.dataset.series;
        for (const tab of buttons) tab.setAttribute('aria-pressed', String(tab === b));
        draw();
    });
    range.addEventListener('change', () => { draw(); drawCooling(); });
    window.addEventListener('resize', () => { draw(); drawCooling(); drawBoots(); });
    return {update};
})();
