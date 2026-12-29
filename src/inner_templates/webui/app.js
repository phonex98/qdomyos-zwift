// Zwift Bridge in the browser: the connection to the app, its home page, menu and questions. The other pages are in
// pages.js. The app side is src/webui.cpp.
'use strict';

const $ = (id) => document.getElementById(id);

// h('button', {class: 'main', onclick: f}, 'Start'): text is always set as text, never as HTML
function h(tag, props, ...children) {
    const el = document.createElement(tag);
    for (const [key, value] of Object.entries(props || {})) {
        if (key.startsWith('on')) el.addEventListener(key.substring(2), value);
        else if (key === 'class') el.className = value;
        else if (key in el && typeof value !== 'string') el[key] = value;
        else if (value !== undefined && value !== null && value !== false) el.setAttribute(key, value);
    }
    el.append(...children.flat().filter((c) => c !== null && c !== undefined && c !== false));
    return el;
}

// ---- connection -----------------------------------------------------------------------------------------------------

const app = { state: null, about: null, theme: null, online: false, socket: null, page: null, editing: false };
const pending = new Map();
// The app answers to every page open: the ids of this one begin with its own prefix
const prefix = Math.random().toString(36).substring(2) + '-';
let lastId = 0;
let lastAnswer = 0;

function ask(action, args) {
    return new Promise((resolve, reject) => {
        // Nothing waits for the connection to come back: a late press must not move the belt
        if (!app.socket || app.socket.readyState !== WebSocket.OPEN) {
            reject(new Error('Not connected to the app'));
            return;
        }
        const id = prefix + (++lastId);
        const timeout = setTimeout(() => {
            pending.delete(id);
            reject(new Error('The app did not answer'));
        }, 15000);
        pending.set(id, { resolve, reject, timeout });
        app.socket.send(JSON.stringify(Object.assign({}, args, { msg: 'ui', id, do: action })));
    });
}

// As ask(), with the error shown; null then. A question of the app ("sure") is asked first
async function run(action, args, question) {
    try {
        return await ask(action, args);
    } catch (error) {
        if (error.message === 'sure' && question) {
            if (await confirmed(question)) return run(action, Object.assign({}, args, { sure: true }));
            return null;
        }
        toast(error.message);
        return null;
    }
}

function setOnline(online) {
    app.online = online;
    $('offline').hidden = online;
    document.querySelectorAll('[data-live]').forEach((el) => { el.disabled = !online; });
}

function connect() {
    const socket = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/webui-ws');
    app.socket = socket;
    socket.onopen = async () => {
        lastAnswer = Date.now();
        socket.send(JSON.stringify({ msg: 'gettheme' }));
        try {
            app.about = await ask('hello');
            setOnline(true);
            if (!app.page || app.page.again) openPage();
        } catch (error) { /* the socket closes and is opened again */ }
    };
    socket.onmessage = (event) => {
        lastAnswer = Date.now();
        let message;
        try { message = JSON.parse(event.data); } catch (error) { return; }
        if (message.msg === 'R_ui' && pending.has(message.id)) {
            const request = pending.get(message.id);
            pending.delete(message.id);
            clearTimeout(request.timeout);
            if (message.error !== undefined) request.reject(new Error(message.error));
            else request.resolve(message.data);
        } else if (message.msg === 'ui_state') {
            showState(message.content);
        } else if (message.msg === 'ui_toast') {
            toast(message.text);
        } else if (message.msg === 'R_gettheme' || message.msg === 'theme') {
            showTheme(message.content);
        }
    };
    socket.onclose = async () => {
        setOnline(false);
        for (const request of pending.values()) {
            clearTimeout(request.timeout);
            request.reject(new Error('Not connected to the app'));
        }
        pending.clear();
        try {
            const login = await (await fetch('/login', { cache: 'no-store' })).text();
            if (login === 'password') await signIn();
        } catch (error) { /* the app is away: try again */ }
        setTimeout(connect, 1500);
    };
}

// The app sees by this that a page is open; no answer means the link is gone even when the socket has not closed
setInterval(() => {
    if (!app.socket || app.socket.readyState !== WebSocket.OPEN) return;
    if (Date.now() - lastAnswer > 9000) app.socket.close();
    else ask('ping').catch(() => {});
    if (Date.now() - lastAnswer > 5000) setOnline(false);
    else if (app.about) setOnline(true);
}, 3000);

async function signIn() {
    for (;;) {
        const field = h('input', { type: 'password', autocomplete: 'current-password' });
        await dialog({ title: 'Zwift Bridge', body: [h('label', {}, 'Password', field)],
            buttons: [{ text: 'Open', value: true, main: true }], stay: true });
        const answer = await fetch('/login', { method: 'POST', body: field.value });
        if (answer.ok) return;
        toast('Wrong password');
        await new Promise((resolve) => setTimeout(resolve, 1000));
    }
}

function showTheme(theme) {
    app.theme = theme;
    if (!theme) return;
    const names = { bg: 'bg', surface: 'surface', surfaceHigh: 'high', surfaceHighest: 'highest', outline: 'outline',
        text: 'text', muted: 'muted', accent: 'accent', accentInk: 'accent-ink', danger: 'danger' };
    for (const [key, name] of Object.entries(names))
        if (theme[key]) document.documentElement.style.setProperty('--' + name, theme[key]);
    document.documentElement.style.colorScheme = theme.dark ? 'dark' : 'light';
}

// The theme for the other pages of the app (charts, workout editor...), as webThemeFragment() of main.qml
function themeFragment() {
    if (!app.theme) return '';
    return '#' + Object.entries(app.theme).map(([key, value]) =>
        key + '=' + encodeURIComponent(key === 'dark' ? (value ? '1' : '0') : value)).join('&');
}

// ---- messages and questions -----------------------------------------------------------------------------------------

function toast(text) {
    const el = h('div', {}, text);
    $('toasts').append(el);
    setTimeout(() => el.remove(), text.length > 60 ? 7000 : 4500);
}

// buttons: {text, value, main, danger}; stay: only a button closes it
function dialog({ title, text, body, buttons, wide, stay }) {
    return new Promise((resolve) => {
        const before = document.activeElement;
        const close = (value) => {
            document.removeEventListener('keydown', keys, true);
            shade.remove();
            if (before && before.isConnected) before.focus();
            resolve(value);
        };
        const row = h('div', { class: 'buttons' }, buttons.map((b) => h('button', {
            class: b.main ? 'main' : b.danger ? 'danger' : '', onclick: () => close(b.value) }, b.text)));
        const card = h('div', { class: 'dialog' + (wide ? ' wide' : ''), role: 'dialog', 'aria-modal': 'true', 'aria-label': title },
            h('h2', {}, title), text ? h('p', {}, text) : null, body || [], row);
        const shade = h('div', { class: 'shade' }, card);
        const keys = (event) => {
            if (!shade.isConnected || shade !== $('questions').lastElementChild) return;
            if (event.key === 'Escape' && !stay) {
                event.stopPropagation();
                close(undefined);
            } else if (event.key === 'Enter' && event.target.tagName === 'INPUT') {
                event.preventDefault();
                const main = row.querySelector('.main');
                if (main) main.click();
            } else if (event.key === 'Tab') {
                const all = [...card.querySelectorAll('button, input, select, a')];
                const edge = event.shiftKey ? all[0] : all[all.length - 1];
                if (document.activeElement === edge || !card.contains(document.activeElement)) {
                    event.preventDefault();
                    (event.shiftKey ? all[all.length - 1] : all[0]).focus();
                }
            }
        };
        document.addEventListener('keydown', keys, true);
        $('questions').append(shade);
        (card.querySelector('input, select') || row.lastElementChild).focus();
    });
}

const confirmed = ({ title, text, yes, danger }) => dialog({ title, text,
    buttons: [{ text: 'Cancel', value: false }, { text: yes, value: true, main: !danger, danger }] });

// The questions the app has open in its own window, which nobody sees here
const mirrored = new Map();
function showQuestions(state) {
    const open = new Set();
    const show = (key, make) => {
        open.add(key);
        if (mirrored.has(key)) return;
        const shade = h('div', { class: 'shade' }, make());
        mirrored.set(key, shade);
        $('questions').append(shade);
        const button = shade.querySelector('.buttons button');
        if (button) button.focus();
    };
    for (const question of state.dialogs) {
        // the text can change while it is open: another question then
        show('dialog' + question.dialog + question.title + question.text, () => h('div', { class: 'dialog', role: 'dialog', 'aria-label': question.title },
            h('h2', {}, question.title), h('p', {}, question.text.trim()),
            h('div', { class: 'buttons' }, question.buttons.map((b, i) => h('button', {
                class: i === question.buttons.length - 1 ? (question.destructive ? 'danger' : 'main') : '',
                onclick: () => run('answer', { dialog: question.dialog, button: b.button }) }, b.text)))));
    }
    if (state.rating) show('rating', ratingCard);
    if (state.garminMfa) show('mfa', () => {
        const code = h('input', { type: 'text', inputmode: 'numeric', autocomplete: 'one-time-code' });
        return h('div', { class: 'dialog', role: 'dialog', 'aria-label': 'Garmin code' }, h('h2', {}, 'Garmin code'),
            h('label', {}, 'Enter the code Garmin sent you', code),
            h('div', { class: 'buttons' }, h('button', { class: 'main', onclick: () => run('garmin_code', { code: code.value.trim() }) }, 'Send')));
    });
    for (const [key, shade] of mirrored) {
        if (!open.has(key)) {
            shade.remove();
            mirrored.delete(key);
        }
    }
}

function ratingCard() {
    const effort = h('input', { type: 'range', min: '0', max: '10', step: '1', value: '5' });
    const shown = h('span', {}, '5');
    effort.addEventListener('input', () => { shown.textContent = effort.value; });
    const feel = h('select', {}, ['Very Bad', 'Bad', 'OK', 'Good', 'Very Good'].map((name, i) =>
        h('option', { value: String(i * 25), selected: i === 2 }, name)));
    const send = (rpe, feeling) => run('rate', { rpe, feel: feeling });
    return h('div', { class: 'dialog', role: 'dialog', 'aria-label': 'How was this workout?' },
        h('h2', {}, 'How was this workout?'),
        h('label', {}, 'Effort, 0 to 10: ', shown, effort), h('label', {}, 'How did you feel?', feel),
        h('div', { class: 'buttons' }, h('button', { onclick: () => send(-1, -1) }, 'Skip'),
            h('button', { class: 'main', onclick: () => send(Number(effort.value), Number(feel.value)) }, 'Save')));
}

// ---- home page ------------------------------------------------------------------------------------------------------

const running = () => !!app.state && app.state.startIcon.endsWith('pause.png');

function showState(state) {
    const was = running();
    app.state = state;
    showQuestions(state);
    const chip = $('run-chip');
    chip.hidden = !(running() && app.page && app.page.name !== 'home');
    chip.textContent = 'Back to the workout';
    if (!was && running() && app.page && app.page.name === 'editor') location.hash = '';
    if (app.page && app.page.update) app.page.update(state);
    if (app.chartsNext && !running() && !state.rating) {
        app.chartsNext = false;
        location.hash = 'charts';
    }
}

async function startPressed() {
    // what the button said when it was pressed
    const answer = await run('start', { pause: running() });
    if (answer !== 'choose') return;
    const choice = await dialog({ title: 'Choose a workout?', text: 'Pick one and press Start Workout: the treadmill follows its speeds.',
        buttons: [{ text: 'Cancel' }, { text: 'Just run', value: 'free' }, { text: 'Choose workout', value: 'choose', main: true }] });
    if (choice === 'free') run('start', { pause: false, free: true });
    else if (choice === 'choose') location.hash = 'workouts';
}

async function stopPressed() {
    const stopped = await run('stop', {}, { title: 'Stop Workout', text: 'Do you really want to stop the current workout?', yes: 'Stop', danger: true });
    // then the charts of the workout, as in the app; a rating comes first
    if (stopped) app.chartsNext = true;
}

async function tilePressed(kind, name) {
    try {
        await ask('tile_button', { kind, name });
    } catch (error) {
        if (error.message !== 'sure') {
            toast(error.message);
            return;
        }
        const choice = await dialog({ title: 'Auto Resistance is off', text: 'The treadmill does not follow this button until Auto Resistance is on. Apply it anyway?',
            buttons: [{ text: 'Cancel' }, { text: 'Turn Auto Resistance on', value: 'enable' }, { text: 'Apply', value: 'apply', main: true }] });
        if (choice === 'apply') run('tile_button', { kind, name, sure: true });
        else if (choice === 'enable' && await run('call', { name: 'toggleAutoResistance' })) run('tile_button', { kind, name });
    }
}

async function speedGoal(index) {
    const goal = await run('speed_goal', { index });
    if (!goal) return;
    const factor = app.state.miles_unit ? 0.621371 : 1;
    const speed = h('input', { type: 'number', step: '0.1', min: '0.1', value: (goal.kmh * factor).toFixed(1) });
    const minutes = h('input', { type: 'number', step: '1', min: '1', max: '1439', value: String(goal.minutes) });
    if (await dialog({ title: 'Required speed goal', body: [
        h('label', {}, 'Average speed (' + (app.state.miles_unit ? 'mph' : 'km/h') + ')', speed), h('label', {}, 'Minutes', minutes)],
        buttons: [{ text: 'Cancel' }, { text: 'Save', value: true, main: true }] }))
        run('speed_goal', { index, kmh: Number(speed.value) / factor, minutes: Number(minutes.value) });
}

// Plain black or white pictures, drawn in the colour of the text (monoIcons of Home.qml)
const monoIcons = ('cadence clock elevationgain fan gears inclination joul jumprope link numbers odometer oscillation pace rowing ruler scale speed steering steps thermometer timer').split(' ');
const iconName = (icon) => icon.substring(icon.lastIndexOf('/') + 1, icon.lastIndexOf('.'));

function vector(viewBox, d, attributes) {
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
    svg.setAttribute('viewBox', viewBox);
    svg.setAttribute('aria-hidden', 'true');
    for (const [key, value] of Object.entries(Object.assign({ d, fill: 'none' }, attributes))) path.setAttribute(key, value);
    svg.append(path);
    return svg;
}
const bluetoothIcon = () => vector('0 0 24 24', 'M6 7l12 10-6 5V2l6 5L6 17', { stroke: 'currentColor', 'stroke-width': '2', 'stroke-linejoin': 'round' });

const iconUrl = (icon) => '/icons/' + icon.substring(icon.lastIndexOf('/') + 1);

function homePage(page) {
    const start = h('button', { class: 'main', 'data-live': '', onclick: startPressed });
    const stop = h('button', { class: 'danger', 'data-live': '', onclick: stopPressed }, 'Stop');
    const lap = h('button', { class: 'round', 'data-live': '', title: 'Lap', 'aria-label': 'Lap', onclick: async () => {
        if (await run('call', { name: 'Lap' })) toast('New lap started!');
    } }, '⚑');
    const search = h('button', { class: 'round', 'data-live': '', title: 'Search for the treadmill', 'aria-label': 'Search for the treadmill', onclick: () => run('search') }, bluetoothIcon());
    const auto = h('button', { class: 'round', 'data-live': '', onclick: () => run('call', { name: 'toggleAutoResistance' }) }, 'A');
    const release = h('button', { 'data-live': '', onclick: () => run('call', { name: 'releaseTargetPower' }) }, 'Release target power');
    const status = h('div', { class: 'status', 'aria-live': 'polite' });
    const offers = h('div', { class: 'column' });
    const grid = h('div', { class: 'tiles' });
    const add = h('div', { class: 'column' });
    page.append(h('div', { class: 'controls' }, search, start, stop, lap, auto, release), status, offers, grid, add);

    let shape = '';
    let offered = '';
    let parts = [];
    const update = (state) => {
        start.textContent = running() ? 'Pause' : 'Start';
        search.classList.toggle('connected', state.device);
        search.title = state.device ? 'Treadmill connected' : 'Search for the treadmill';
        auto.style.opacity = state.autoResistance ? '1' : '.5';
        auto.title = state.autoResistance ? 'Auto Resistance is on' : 'Auto Resistance is off';
        auto.setAttribute('aria-label', auto.title);
        auto.setAttribute('aria-pressed', String(state.autoResistance));
        release.hidden = !state.targetPowerReleaseVisible;
        status.textContent = [state.device ? '' : state.search || state.info, state.workoutName, state.instructorName].filter(Boolean).join(' · ');

        const offer = JSON.stringify([state.heartRateSensorSuggestions, state.machineHeartRateOffer, state.consoleTypeHint]);
        if (offer !== offered) {
            offered = offer;
            offers.replaceChildren(...offerCards(state));
        }

        const tiles = state.tiles.filter((tile) => tile.visibleItem);
        const now = JSON.stringify([app.editing, tiles.map((t) => [t.identificator, t.index, t.writable, t.largeButton, t.icon,
            t.chartMetric, t.chartFull, t.cellColumns, t.cellRows, t.averagesShown])]);
        if (now !== shape) {
            shape = now;
            parts = tiles.map(tileElement);
            grid.replaceChildren(...parts.map((p) => p.el));
            drawCharts();
            if (app.editing) hiddenTiles(add);
            else add.replaceChildren();
        }
        tiles.forEach((tile, i) => parts[i].update(tile));
    };
    async function drawCharts() {
        for (const part of parts) {
            if (!part.chart || !app.online) continue;
            try {
                part.chart(await ask('chart', { metric: part.tile.chartMetric, seconds: part.tile.chartMinutes * 60 }));
            } catch (error) { return; }
        }
    }
    const timer = setInterval(drawCharts, 5000);
    if (app.state) update(app.state);
    return { update, close: () => clearInterval(timer) };
}

function offerCards(state) {
    const cards = [];
    const card = (text, buttons) => cards.push(h('div', { class: 'card bar' }, h('div', { style: 'flex:1' }, text), buttons));
    for (const sensor of state.heartRateSensorSuggestions || [])
        card('Heart rate sensor nearby: ' + sensor.name, [
            h('button', { class: 'main', onclick: () => run('heart_sensor', { name: sensor.name, address: sensor.address }) }, 'Connect'),
            h('button', { onclick: () => run('heart_sensor') }, 'Not now'),
            state.heartRateSensorOfferOnTap ? null : h('button', { onclick: () => run('heart_sensor', { never: true }) }, "Don't ask again")]);
    if (state.machineHeartRateOffer && state.machineHeartRateOffer.text)
        card(state.machineHeartRateOffer.text, [
            h('button', { class: 'main', onclick: () => run('call', { name: 'machineHeartRateUse' }) }, 'Use the machine'),
            h('button', { onclick: () => run('call', { name: 'machineHeartRateDismiss' }) }, 'Not now')]);
    const hint = state.consoleTypeHint || {};
    if (hint.hint === 4 || hint.hint === 5)
        card(hint.hint === 4 ? 'Zwift Bridge found ' + hint.name + ' but does not know it. If it is your treadmill, choose it in Settings.'
            : hint.name + ' is connected but sends no data.', [
            h('button', { onclick: () => { location.hash = 'settings/ftms_treadmill'; } }, 'Open settings'),
            h('button', { onclick: () => run('hint_dismiss') }, 'Not now'),
            h('button', { onclick: () => run('hint_dismiss', { never: true }) }, "Don't ask again")]);
    return cards;
}

function tileElement(tile) {
    const part = { tile };
    const name = h('span', {});
    const value = h('div', { class: 'value' });
    const second = h('div', { class: 'second' });
    const step = (kind, sign, id) => h('button', { class: 'step', 'data-live': '', disabled: !app.online,
        onclick: () => tilePressed(kind, id) }, sign);
    const minus = tile.writable ? step('minus', '−', tile.minusName) : null;
    const plus = tile.writable ? step('plus', '+', tile.plusName) : null;
    const goal = { required_speed: 1, required_speed_2: 2, required_speed_3: 3 }[tile.identificator];
    let large = null;
    if (tile.largeButton) {
        large = h('button', { class: 'large', 'data-live': '', disabled: !app.online, onclick: () => {
            if (tile.identificator === 'black_screen') blackScreen();
            else tilePressed('large', tile.identificator);
        } });
    }
    const el = h('section', { class: 'tile' + (tile.cellRows < 1 ? ' half' : '') + (tile.chartFull ? ' full' : '') + (app.editing ? ' editing' : '') },
        large ? null : h('div', { class: 'name' }, tile.icon ? h('img', { src: iconUrl(tile.icon), alt: '', class: monoIcons.includes(iconName(tile.icon)) ? 'mono' : '', onerror: (e) => e.target.remove() }) : null, name),
        large || h('div', { class: 'middle' }, minus, value, plus), large ? null : second);
    el.style.gridRow = 'span ' + Math.round(tile.cellRows * 2);
    el.style.gridColumn = 'span ' + tile.cellColumns;
    if (goal && !app.editing) {
        value.style.cursor = 'pointer';
        value.tabIndex = 0;
        value.setAttribute('role', 'button');
        value.addEventListener('click', () => speedGoal(goal));
        value.addEventListener('keydown', (e) => { if (e.key === 'Enter') speedGoal(goal); });
    }
    if (tile.chartMetric) part.chart = (points) => {
        const old = el.querySelector('svg');
        if (old) old.remove();
        el.append(sparkline(points));
    };
    if (app.editing) editable(el, tile);
    part.el = el;
    part.update = (now) => {
        part.tile = now;
        if (large) {
            large.textContent = now.largeButtonLabel;
            large.style.background = now.largeButtonColor;
            large.style.color = '#fff';
            return;
        }
        name.textContent = now.name;
        if (minus) minus.setAttribute('aria-label', now.name + ' minus');
        if (plus) plus.setAttribute('aria-label', now.name + ' plus');
        value.textContent = now.value;
        value.className = 'value' + (now.value.length > 14 ? ' longer' : now.value.length > 7 ? ' long' : '');
        value.style.color = now.valueFontColor === 'white' ? '' : now.valueFontColor;
        second.textContent = now.averagesShown || !(now.averages && now.averages.average) ? now.secondLine : now.averages.zone || '';
    };
    part.update(tile);
    return part;
}

function sparkline(points) {
    const known = points.filter((p) => p !== null);
    const low = Math.min(...known);
    const high = Math.max(...known);
    let d = '';
    points.forEach((p, i) => {
        if (p === null || known.length < 2) return;
        const y = high === low ? 50 : 95 - (p - low) / (high - low) * 90;
        d += (d ? 'L' : 'M') + (i / (points.length - 1) * 100).toFixed(2) + ' ' + y.toFixed(2);
    });
    const svg = vector('0 0 100 100', d, { stroke: 'var(--accent)', 'stroke-width': '2', 'vector-effect': 'non-scaling-stroke' });
    svg.setAttribute('preserveAspectRatio', 'none');
    return svg;
}

function blackScreen() {
    const shade = h('button', { class: 'shade', style: 'background:#000;border:0;border-radius:0;width:100%', 'aria-label': 'Black screen, press to leave', onclick: () => shade.remove() });
    document.body.append(shade);
    shade.focus();
}

// Edit mode: drag a tile to its new place, or open it for its size, chart and averages
function editable(el, tile) {
    const change = (what, args) => run('tile', Object.assign({ what, index: tile.index, tile: tile.identificator }, args));
    el.draggable = true;
    el.addEventListener('dragstart', (event) => event.dataTransfer.setData('text/plain', JSON.stringify([tile.index, tile.identificator])));
    el.addEventListener('dragover', (event) => event.preventDefault());
    el.addEventListener('drop', (event) => {
        event.preventDefault();
        let from;
        try { from = JSON.parse(event.dataTransfer.getData('text/plain')); } catch (error) { return; }
        if (from[0] !== tile.index) run('tile', { what: 'move', index: from[0], tile: from[1], to: tile.index });
    });
    el.append(h('button', { class: 'edit', 'aria-label': 'Edit ' + (tile.name || tile.largeButtonLabel), onclick: async () => {
        const last = app.state.tiles.length - 1;
        const place = h('input', { type: 'number', min: '1', max: String(last + 1), value: String(tile.index + 1) });
        const size = h('select', {}, [['1x1', 'Normal'], ['2x1', 'Wide'], ['1x2', 'High'], ['2x2', 'Large'], ['1x0.5', 'Half height']].map(([v, t]) =>
            h('option', { value: v, selected: v === tile.cellColumns + 'x' + tile.cellRows }, t)));
        const averages = h('input', { type: 'checkbox', checked: tile.averagesShown });
        const chartable = await run('tile', { what: 'chartable', index: tile.index, tile: tile.identificator });
        const old = !tile.chartMetric ? 'off' : tile.chartFull ? 'full' : 'curve';
        const style = h('select', {}, [['off', 'Off'], ['curve', 'Value and curve'], ['full', 'Full tile chart']].map(([v, t]) =>
            h('option', { value: v, selected: v === old }, t)));
        const minutes = h('input', { type: 'number', min: '1', max: '120', value: String(tile.chartMinutes) });
        const choice = await dialog({ title: tile.name || tile.largeButtonLabel || 'Tile', body: [
            h('label', {}, 'Place', place), h('label', {}, 'Size', size),
            tile.averages && tile.averages.average ? h('label', {}, averages, ' Show average and maximum') : null,
            chartable ? [h('label', {}, 'Chart', style), h('label', {}, 'Minutes shown (all chart tiles)', minutes)] : null].flat().filter(Boolean),
        buttons: [{ text: 'Remove tile', value: 'remove', danger: true }, { text: 'Cancel' }, { text: 'Save', value: 'save', main: true }] });
        if (choice === 'remove') change('remove');
        if (choice !== 'save') return;
        const [columns, rows] = size.value.split('x').map(Number);
        if (columns !== tile.cellColumns || rows !== tile.cellRows) await change('cells', { columns, rows });
        if (averages.checked !== tile.averagesShown) await change('averages', { shown: averages.checked });
        if (chartable && (style.value !== old || Number(minutes.value) !== tile.chartMinutes)) await change('chart', { style: style.value, minutes: Number(minutes.value) });
        const to = Math.min(last, Math.max(0, Number(place.value) - 1));
        if (to !== tile.index) await change('move', { to });
    } }));
}

async function hiddenTiles(box) {
    const tiles = await run('tile', { what: 'hidden' });
    if (!tiles || !app.editing) return;
    box.replaceChildren(h('h2', {}, 'Add tiles'), h('div', { class: 'bar' }, tiles.map((tile) =>
        h('button', { onclick: () => run('tile', { what: 'add', index: tile.index, tile: tile.identificator }) },
            '+ ' + (tile.name || tile.largeButtonLabel || tile.identificator)))));
}

// ---- keyboard shortcuts of the app (Settings > Keyboard Shortcuts), in the form of Qt ("Ctrl+Up") ----------------------

document.addEventListener('keydown', (event) => {
    if (event.repeat || !app.online || !app.page || app.page.name !== 'home' || $('questions').childElementCount ||
        ['INPUT', 'SELECT', 'TEXTAREA'].includes(event.target.tagName) ||
        ((event.key === 'Enter' || event.key === ' ') && event.target.tagName === 'BUTTON'))
        return;
    const keys = shortcutText(event);
    if (keys) ask('shortcut', { keys }).catch(() => {});
});

function shortcutText(event) {
    if (['Control', 'Shift', 'Alt', 'Meta'].includes(event.key)) return '';
    const names = { ArrowUp: 'Up', ArrowDown: 'Down', ArrowLeft: 'Left', ArrowRight: 'Right', ' ': 'Space', Escape: 'Esc',
        PageUp: 'PgUp', PageDown: 'PgDown', Delete: 'Del', Insert: 'Ins', Enter: 'Return' };
    const key = names[event.key] || (event.key.length === 1 ? event.key.toUpperCase() : event.key);
    return (event.ctrlKey ? 'Ctrl+' : '') + (event.altKey ? 'Alt+' : '') + (event.shiftKey ? 'Shift+' : '') + (event.metaKey ? 'Meta+' : '') + key;
}
