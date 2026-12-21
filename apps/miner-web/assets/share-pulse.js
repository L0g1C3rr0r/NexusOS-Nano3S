// SPDX-License-Identifier: MIT
const NexusSharePulse = (() => {
    const lanes = new Map();
    const labels = ['Hashrate', 'Temperature', 'Voltage', 'Avg. clock', 'Hardware errors', 'Valid nonces'];
    let selected = null, readings = [], age = null, previous = null, current = null;
    // The Nano 3S completes a hardware speed window about every 131 seconds.
    // Allow polling jitter, but expire old values before two windows elapse.
    const maxAge = 180;
    const warmupSeconds = 15 * 60;
    const holdMs = 20000;
    let lastGood = 0, lastUptime = 0, lastMode, expiry, speedExpiry, reconnecting = false;
    function warming(data) {
        // Use uptime at capture. Polling the same early sample after warmup
        // must never turn it into the first strike.
        return data?.sys_status === '1' && Number(data.elapsed) - (age || 0) < warmupSeconds;
    }
    // Both dashboard sections use the same completed chip measurement. Pool
    // shares are a separate estimate and must never fill missing chip speeds.
    function hardware(data) {
        const age = data?.speed_age_s === '' || data?.speed_age_s == null ? null : Number(data.speed_age_s);
        const fresh = age >= 0 && age !== null && age <= maxAge && data?.speed_window_s > 0;
        const rows = data?.chip_stats;
        const readings = Array.from({length:12}, (_, i) => {
            const c = rows?.[i] || {};
            const ghs = fresh && Number.isFinite(c.ghs) && c.ghs > 0 ? c.ghs : null;
            return {...c, ghs, error_pct:ghs == null ? null : c.error_pct};
        });
        let active = 0, overlap = 0;
        const pools = {};
        for (let slot = 1; slot <= 4; slot++) {
            const row = data?.['pool_stats'+slot];
            const mask = row?.active && !row.dead && Number.isInteger(row.chip_mask) &&
                row.chip_mask > 0 && row.chip_mask <= 0xfff ? row.chip_mask : 0;
            overlap |= active & mask;
            active |= mask;
            pools[slot] = {mask, rate:'—', share:'—'};
        }
        // Only divide by a complete board. A missing lane must not make the
        // remaining pool appear to be using 100% of the miner.
        const total = active === 0xfff && !overlap && readings.every(c => c.ghs != null) ?
            readings.reduce((sum,c) => sum + c.ghs, 0) : null;
        if (data?.sys_status === '1') {
            for (const pool of Object.values(pools)) {
                if (!pool.mask || (pool.mask & overlap)) continue;
                const chips = readings.filter((c,i) => pool.mask & (1 << i));
                if (chips.some(c => c.ghs == null)) continue;
                const ghs = chips.reduce((sum,c) => sum + c.ghs, 0);
                pool.rate = ghs >= 1000 ? (ghs/1000).toFixed(3)+' TH/s' : ghs.toFixed(1)+' GH/s';
                if (total) pool.share = (100 * ghs / total).toFixed(2)+'%';
            }
        }
        return {age, readings, active, pools};
    }
    function allocation(target, share) {
        const label = document.createElement('span');
        label.textContent = target+'% target · ';
        const measured = document.createElement('span');
        measured.className = 'hardware-share';
        measured.textContent = share;
        label.appendChild(measured);
        const suffix = document.createElement('span');
        suffix.textContent = ' measured';
        label.appendChild(suffix);
        return label;
    }
    function measure(data, mask) {
        const rates = readings.filter((c,i) => (mask & (1 << i)) && c.ghs != null)
            .map(c => c.ghs).sort((a,b) => a-b);
        if (rates.length < 3 || data.sys_status !== '1' || warming(data)) {
            previous = current = null;
            return;
        }
        const mid = Math.floor(rates.length / 2);
        const median = (rates[mid] + rates[(rates.length-1) >> 1]) / 2;
        const stamp = data.speed_window_s;
        // Compare hardware windows, never consecutive one-second browser polls.
        if (!current || current.mode !== data.workingmode || stamp < current.stamp ||
                stamp - current.stamp > maxAge) previous = current = null;
        if (stamp !== current?.stamp) {
            previous = current;
            current = {stamp, mode:data.workingmode, ratios:readings.map((c,i) =>
                (mask & (1 << i)) && c.ghs != null ? c.ghs / median : null)};
        }
        readings.forEach((c,i) => {
            if (!(mask & (1 << i)) || c.ghs == null || c.ghs >= .85 * median) return;
            const last = previous?.ratios[i], ratio = current.ratios[i];
            if (last == null || ratio == null || Math.max(last,ratio) >= .85) return;
            c.alert = Math.max(last,ratio) < .65 ? 'low' : 'watch';
            c.note = Math.round((1-ratio)*100)+'% below the active chip median of '+Math.round(median)+' GH/s';
        });
    }
    function showDetails(view) {
        const {panel, chips} = view;
        const open = chips.has(selected);
        for (const [id,chip] of chips) {
            const c = readings[id-1];
            const rate = c.ghs == null ? '—' : Math.round(c.ghs).toString();
            chip.querySelector('.chip-rate').textContent = rate;
            if (c.alert) chip.dataset.alert = c.alert;
            else delete chip.dataset.alert;
            const label = 'Chip '+id+' · '+(c.ghs == null ? 'Speed unavailable' : rate+' GH/s')+
                (c.note ? ' · '+c.note : '');
            chip.title = label;
            chip.setAttribute('aria-label', label);
            chip.setAttribute('aria-expanded', String(id === selected));
        }
        panel.hidden = !open;
        if (!open) return;
        const c = readings[selected-1];
        panel.querySelector('h3').textContent = 'Chip '+selected+' · '+view.lane.querySelector('b').textContent;
        const fmt = (v,unit,digits=0) => Number.isFinite(v) ?
            v.toLocaleString(undefined, {maximumFractionDigits:digits})+unit : '—';
        const values = [fmt(c.ghs,' GH/s',2),fmt(c.temp_c,' °C'),fmt(c.mv,' mV'),
            fmt(c.mhz,' MHz',2),fmt(c.error_pct,'%',2),fmt(c.nonces,'')];
        panel.querySelectorAll('dd').forEach((dd,i) => dd.textContent = values[i]);
        panel.querySelector('.caption').textContent = reconnecting ? 'Last received readings' : c.ghs != null ?
            'Hardware sample · '+age+'s ago' : age > maxAge ? 'Speed sample expired' : 'Waiting for a valid speed sample';
        panel.querySelector('.pulse-note').textContent = c.note || '';
    }
    function select(id) {
        selected = id;
        for (const view of lanes.values()) showDetails(view);
    }
    function createLane(slot, mask, session, endpoint, columns) {
        const lane = document.createElement('div');
        lane.className = 'pulse-lane';
        lane.dataset.slot = slot;
        lane.innerHTML = '<div class="pulse-head"><span><b></b><small></small></span>'+
            '<span class="rate"><span class="caption">Hardware</span> <span class="hardware-rate"></span></span></div>' +
            '<div class="pulse-foot"><span class="latest-share"></span><span class="total"></span></div>'+
            '<section class="pulse-detail" hidden><div class="pulse-heading"><h3></h3>'+
            '<button type="button">Close ×</button></div><dl>'+
            labels.map(label=>'<div><dt>'+label+'</dt><dd></dd></div>').join('')+
            '</dl><p class="caption"></p><p class="pulse-note"></p></section>';
        const panel = lane.querySelector('.pulse-detail');
        panel.id = 'chip-detail-'+slot;
        const chips = new Map();
        function close() {
            const active = chips.get(selected);
            select(null);
            active?.focus();
        }
        panel.querySelector('button').onclick = close;
        lane.onkeydown = event => {
            if (event.key === 'Escape' && !panel.hidden) close();
        };
        let track;
        for (let id = 1; id <= 12; id++) {
            if (!(mask & (1 << (id - 1)))) continue;
            if (chips.size % columns === 0) {
                track = document.createElement('div');
                track.className = 'pulse-track';
                track.innerHTML = '<i class="pulse-wire"></i>';
                lane.insertBefore(track,lane.querySelector('.pulse-foot'));
            }
            const chip = document.createElement('button');
            chip.type = 'button';
            chip.className = 'pulse-chip';
            chip.innerHTML = '<span class="chip-id">'+id+'</span>'+
                '<span class="chip-speed"><span class="chip-rate"></span> <span class="chip-unit">GH/s</span></span>';
            chip.setAttribute('aria-controls',panel.id);
            chip.onclick = () => select(selected === id ? null : id);
            chips.set(id, chip);
            track.appendChild(chip);
        }
        return {lane, panel, chips, mask, session, endpoint, columns, accepted:null};
    }
    function highlight(view, id) {
        for (const [number, chip] of view.chips)
            chip.classList.toggle('latest', number === id);
        view.lane.querySelector('.latest-share').textContent = id ? 'Last accepted · chip ' + id : '';
    }
    function animate(view, id, delay, duration) {
        const chip = view.chips.get(id);
        if (!chip || !chip.animate || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
        const start = chip.offsetLeft + chip.offsetWidth / 2 - 3;
        const track = chip.parentElement;
        const end = track.clientWidth - 8;
        chip.animate([{background:'#365461',color:'#fff'},{background:'#132329'}],{duration,delay});
        const spark = document.createElement('i');
        spark.className = 'pulse-spark';
        spark.setAttribute('aria-hidden','true');
        track.appendChild(spark);
        const motion = spark.animate([
            {transform:'translate('+start+'px,-12px)',opacity:1},
            {offset:.22,transform:'translate('+start+'px,0)',opacity:1},
            {offset:.94,transform:'translate('+end+'px,0)',opacity:1},
            {transform:'translate('+end+'px,0)',opacity:0}
        ],{duration,delay,easing:'ease-out'});
        motion.onfinish = motion.oncancel = () => spark.remove();
    }
    function interrupted() {
        if (!lanes.size) return;
        const delay = Date.now() - lastGood;
        if (delay >= holdMs) return update(null);
        if (reconnecting) return;
        reconnecting = true;
        document.getElementById('pulse-hint').textContent = 'Reconnecting · Showing last readings';
        // Keep the existing DOM and selection, without retaining a dashboard
        // response or animating a backlog of shares when the feed resumes.
        for (const view of lanes.values()) {
            view.accepted = null;
            showDetails(view);
        }
        expiry = setTimeout(() => update(null), holdMs - delay);
        const remaining = (maxAge + 1 - age) * 1000 - delay;
        if (age != null && age <= maxAge && remaining < holdMs - delay) {
            speedExpiry = setTimeout(() => {
                previous = current = null;
                readings = readings.map(c => ({...c, ghs:null, error_pct:null, alert:null, note:null}));
                for (const view of lanes.values()) showDetails(view);
                document.querySelectorAll('.hardware-rate, .hardware-share').forEach(el => el.textContent = '—');
                document.getElementById('pulse-hint').textContent = 'Reconnecting · Speed sample expired';
                document.getElementById('pulse-alert').textContent = '';
            }, Math.max(0, remaining));
        }
    }
    function update(data, sample = hardware(data)) {
        const container = document.getElementById('pulse-lanes');
        const empty = document.getElementById('pulse-empty');
        const {active, pools} = sample;
        // A missing assignment during an otherwise unchanged mining session
        // can be transient. Respect explicit stops, reroutes and restarts.
        if (!active && lanes.size && data?.sys_status === '1' && data.pool_mode === lastMode &&
                Number(data.elapsed) >= lastUptime && [...lanes].every(([slot, view]) => {
                    const row = data['pool_stats'+slot];
                    return data['pool'+slot] === view.endpoint &&
                        (!row || (row.active && !row.dead && row.pulse_session === view.session));
                })) return interrupted();
        clearTimeout(expiry);
        clearTimeout(speedExpiry);
        reconnecting = false;
        if (Number(data?.elapsed) < lastUptime) previous = current = null;
        lastUptime = Number(data?.elapsed);
        lastMode = data?.pool_mode;
        lastGood = Date.now();
        ({age, readings} = sample);
        measure(data, active);
        if (selected && !(active & (1 << (selected-1)))) selected = null;
        const columns = container.clientWidth < 304 ? 4 : container.clientWidth < 660 ? 6 : 12;
        for (let slot=1; slot<=4; slot++) {
            const row = data?.['pool_stats'+slot];
            const {mask, rate, share} = pools[slot];
            const endpoint = data?.['pool'+slot];
            let view = lanes.get(slot);
            const sameSession = view && endpoint === view.endpoint && row?.pulse_session === view.session;
            if (view && (!sameSession || mask !== view.mask || columns !== view.columns)) {
                view.lane.remove();
                lanes.delete(slot);
            }
            if (!mask) continue;
            if (!lanes.has(slot)) {
                const previous = sameSession ? view.accepted : null;
                view = createLane(slot, mask, row.pulse_session, endpoint, columns);
                view.accepted = previous;
                lanes.set(slot, view);
                const next = Array.from(container.children).find(el => Number(el.dataset.slot) > slot);
                container.insertBefore(view.lane, next || null);
            }
            const split = data.pool_mode === 'split';
            const name = data['coin'+slot] || 'Pool '+slot;
            view.lane.querySelector('b').textContent = name;
            showDetails(view);
            const setup = view.lane.querySelector('small');
            setup.textContent = view.chips.size+(view.chips.size===1?' chip':' chips');
            if (split) setup.append(' · ',allocation(data['percent'+slot], share));
            view.lane.querySelector('.hardware-rate').textContent = rate;
            view.lane.querySelector('.total').textContent = row.accepted.toLocaleString()+' accepted';
            const count = view.accepted === null ? 0 : Math.min(8, Math.max(0,row.accepted-view.accepted));
            const trail = row.share_trail >>> 0;
            highlight(view, trail & 15);
            for (let i=count-1; i>=0; i--) {
                const duration=Math.min(700,900/count);
                animate(view,(trail >>> (i*4)) & 15,(count-1-i)*duration,duration);
            }
            view.accepted = row.accepted;
        }
        empty.hidden = lanes.size > 0;
        const hint = document.getElementById('pulse-hint');
        hint.hidden = !lanes.size;
        const sampled = readings.some((c,i) => (active & (1 << i)) && c.ghs != null);
        const timing = sampled ? 'Chip speeds · '+age+'s ago' :
            age > maxAge ? 'Speed sample expired' : 'Waiting for chip speeds';
        hint.textContent = timing + (warming(data) ? ' · Warming up · Low hashrate alerts paused' :
            ' · Select a chip for details');
        const warnings = readings.flatMap((c,i) => c.alert ? [i+1] : []);
        const note = document.getElementById('pulse-alert');
        const message = warnings.length ? 'Low hashrate for two samples · '+warnings.map(i=>'Chip '+i).join(', ') : '';
        if (note.textContent !== message) note.textContent = message;
    }
    return {hardware, allocation, update, interrupted, holdMs};
})();
