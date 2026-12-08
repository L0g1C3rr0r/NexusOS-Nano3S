// SPDX-License-Identifier: MIT
const NexusSharePulse = (() => {
    const lanes = new Map();
    function createLane(slot, mask, session, endpoint) {
        const lane = document.createElement('div');
        lane.className = 'pulse-lane';
        lane.dataset.slot = slot;
        lane.innerHTML = '<div class="pulse-head"><span><b></b><small></small></span><span class="rate"></span></div>' +
            '<div class="pulse-track"><i class="pulse-wire"></i></div>' +
            '<div class="pulse-foot"><span class="latest-share"></span><span class="total"></span></div>';
        const track = lane.querySelector('.pulse-track');
        const chips = new Map();
        for (let id = 1; id <= 12; id++) {
            if (!(mask & (1 << (id - 1)))) continue;
            const chip = document.createElement('span');
            chip.className = 'pulse-chip';
            chip.textContent = id;
            chip.title = 'Chip ' + id;
            chips.set(id, chip);
            track.appendChild(chip);
        }
        return {lane, track, chips, mask, session, endpoint, accepted:null};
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
        const end = view.track.clientWidth - 8;
        chip.animate([{background:'#365461',color:'#fff'},{background:'#132329'}],{duration,delay});
        const spark = document.createElement('i');
        spark.className = 'pulse-spark';
        spark.setAttribute('aria-hidden','true');
        view.track.appendChild(spark);
        const motion = spark.animate([
            {transform:'translate('+start+'px,-12px)',opacity:1},
            {offset:.22,transform:'translate('+start+'px,0)',opacity:1},
            {offset:.94,transform:'translate('+end+'px,0)',opacity:1},
            {transform:'translate('+end+'px,0)',opacity:0}
        ],{duration,delay,easing:'ease-out'});
        motion.onfinish = motion.oncancel = () => spark.remove();
    }
    function update(data) {
        const container = document.getElementById('pulse-lanes');
        const empty = document.getElementById('pulse-empty');
        for (let slot=1; slot<=4; slot++) {
            const row = data?.['pool_stats'+slot];
            const mask = row?.active ? row.chip_mask & 0xfff : 0;
            const endpoint = data?.['pool'+slot];
            let view = lanes.get(slot);
            const sameSession = view && endpoint === view.endpoint && row?.pulse_session === view.session;
            if (view && (!sameSession || mask !== view.mask)) {
                view.lane.remove();
                lanes.delete(slot);
            }
            if (!mask) continue;
            if (!lanes.has(slot)) {
                const previous = sameSession ? view.accepted : null;
                view = createLane(slot, mask, row.pulse_session, endpoint);
                view.accepted = previous;
                lanes.set(slot, view);
                const next = Array.from(container.children).find(el => Number(el.dataset.slot) > slot);
                container.insertBefore(view.lane, next || null);
            }
            const split = data.pool_mode === 'split';
            const name = data['coin'+slot] || 'Pool '+slot;
            view.lane.querySelector('b').textContent = name;
            view.lane.querySelector('small').textContent = (split ? data['percent'+slot] : 100) +
                '% · '+view.chips.size+(view.chips.size===1?' chip':' chips');
            view.lane.querySelector('.rate').textContent = formatPoolRate(row.local_ths_5m);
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
    }
    return {update};
})();
