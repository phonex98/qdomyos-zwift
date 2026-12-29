// The other pages of the web interface: workouts, routes, history, settings, profiles...
'use strict';

const formatDate = (time) => new Date(time).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' });

function save(name, base64) {
    const bytes = Uint8Array.from(atob(base64), (c) => c.charCodeAt(0));
    const url = URL.createObjectURL(new Blob([bytes]));
    h('a', { href: url, download: name.substring(name.lastIndexOf('/') + 1) }).click();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
}

function readFile(file) {
    return new Promise((resolve, reject) => {
        const reader = new FileReader();
        reader.onload = () => resolve(reader.result.substring(reader.result.indexOf(',') + 1));
        reader.onerror = () => reject(reader.error);
        reader.readAsDataURL(file);
    });
}

// A button that uploads files from the computer or phone to a folder of the app
function uploadButton(text, kind, accept, after) {
    const input = h('input', { type: 'file', multiple: true, accept, hidden: true });
    input.addEventListener('change', async () => {
        let count = 0;
        for (const file of input.files) {
            if (await run('upload', { kind, name: file.name, data: await readFile(file) },
                { title: 'Replace the file?', text: file.name + ' is already there.', yes: 'Replace' })) count++;
        }
        input.value = '';
        if (count) {
            toast(count === 1 ? 'File added' : count + ' files added');
            after();
        }
    });
    return h('span', {}, input, h('button', { 'data-live': '', onclick: () => input.click() }, text));
}

// A page of the app itself (charts, map, editor) inside this one
function frame(page, address, ...bar) {
    page.classList.add('frame');
    if (bar.length) page.append(h('div', { class: 'bar' }, bar));
    page.append(h('iframe', { src: address + themeFragment(), title: $('title').textContent, allowfullscreen: true }));
}

// ---- workouts, routes, settings files -------------------------------------------------------------------------------

function fileList(page, { kind, accept, empty, upload, actions, intro }) {
    const list = h('ul', { class: 'rows' });
    const search = h('input', { type: 'search', placeholder: 'Search', 'aria-label': 'Search', oninput: draw });
    let files = [];
    page.append(h('div', { class: 'column' }, intro ? h('p', { class: 'muted' }, intro) : null,
        h('div', { class: 'bar' }, search, uploadButton(upload, kind, accept, load)), list));
    async function load() {
        const found = await run('files', { kind });
        if (!found) return;
        files = found.sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
        draw();
    }
    function draw() {
        const words = search.value.trim().toLowerCase();
        const shown = files.filter((f) => f.name.toLowerCase().includes(words));
        list.replaceChildren(...shown.map((file) => {
            const name = file.name.substring(0, file.name.lastIndexOf('.'));
            return h('li', {}, h('div', { class: 'what' }, name, h('small', {}, file.name.substring(file.name.lastIndexOf('.') + 1).toUpperCase() + ' · ' + formatDate(file.time))),
                actions(file, name),
                h('button', { 'data-live': '', onclick: async () => {
                    const data = await run('download', { kind, name: file.name });
                    if (data) save(file.name, data);
                } }, 'Download'),
                h('button', { class: 'danger', 'data-live': '', onclick: async () => {
                    if (await confirmed({ title: 'Delete the file?', text: file.name, yes: 'Delete', danger: true }) &&
                        await run('delete', { kind, name: file.name })) load();
                } }, 'Delete'));
        }));
        if (!shown.length) list.append(h('li', {}, files.length ? 'Nothing matches the search.' : empty));
    }
    load();
    return { again: true, load };
}

async function startWorkout(name) {
    if (await run('start_file', { kind: 'training', name })) location.hash = '';
}

function workoutsPage(page) {
    return fileList(page, { kind: 'training', accept: '.zwo,.xml,.fit,.mrc,.erg,.json,.xsr', upload: 'Add workout files',
        empty: 'No workouts yet. Add .zwo files here, or make one in the workout editor.',
        actions: (file, name) => [
            h('button', { 'data-live': '', onclick: async () => {
                if (!await run('preview', { kind: 'training', name: file.name })) return;
                const view = h('iframe', { src: '/workoutpreview/preview.html' + themeFragment(), title: 'Preview', style: 'height:55vh' });
                if (await dialog({ title: name, body: [view], wide: true, buttons: [{ text: 'Close' }, { text: 'Start Workout', value: true, main: true }] }))
                    startWorkout(file.name);
            } }, 'Preview'),
            h('button', { class: 'main', 'data-live': '', onclick: () => startWorkout(file.name) }, 'Start Workout')] });
}

function gpxPage(page) {
    return fileList(page, { kind: 'gpx', accept: '.gpx', upload: 'Add GPX files', empty: 'No GPX routes yet.',
        intro: 'The treadmill follows the slopes of the route.',
        actions: (file) => h('button', { class: 'main', 'data-live': '', onclick: async () => {
            if (await run('open', { kind: 'gpx', name: file.name })) {
                toast('The route is loaded. Press Start to begin!');
                location.hash = '';
            }
        } }, 'Open') });
}

async function loadSettingsFile(kind, file, name) {
    if (!await confirmed({ title: 'Load ' + name + '?', text: 'The settings in it replace the ones in use now. Zwift Bridge restarts to apply them.', yes: 'Load' })) return;
    if (await run('open', { kind, name: file.name })) restart();
}

async function restart() {
    if (running()) {
        toast('Stop the workout first, then restart from the menu');
        return;
    }
    if (await run('call', { name: 'restart' })) toast('Zwift Bridge is restarting, this takes a few seconds');
}

function profilesPage(page) {
    const name = h('input', { type: 'text', value: app.state ? app.state.profileName : '', 'aria-label': 'Profile name' });
    page.append(h('div', { class: 'column card' }, h('h2', {}, 'Profile in use'),
        h('div', { class: 'bar' }, name,
            h('button', { class: 'main', 'data-live': '', onclick: async () => {
                if (await run('save_profile', { name: name.value })) {
                    toast('Profile saved correctly!');
                    list.load();
                }
            } }, 'Save'),
            h('button', { 'data-live': '', onclick: async () => {
                const choice = await dialog({ title: 'New profile', text: 'Every setting goes back to its default value. Save the current profile first?',
                    buttons: [{ text: 'Cancel' }, { text: 'Do not save', value: 'new', danger: true }, { text: 'Save, then new', value: 'save', main: true }] });
                if (!choice || (choice === 'save' && !await run('save_profile', { name: name.value }))) return;
                if (await run('call', { name: 'restoreSettings' })) {
                    name.value = '';
                    list.load();
                    toast('New profile with default values. Save it with a name, then restart from the menu.');
                    name.focus();
                }
            } }, 'New profile'))));
    const list = fileList(page, { kind: 'profiles', accept: '.qzs', upload: 'Add profile files', empty: 'No saved profiles yet.',
        actions: (file, title) => h('button', { 'data-live': '', onclick: () => loadSettingsFile('profiles', file, title) }, 'Load') });
    return list;
}

function backupsPage(page) {
    page.append(h('div', { class: 'column bar' }, h('button', { class: 'main', 'data-live': '', onclick: async () => {
        if (await run('call', { name: 'saveSettings' })) {
            toast('Settings saved');
            list.load();
        }
    } }, 'Save the current settings')));
    const list = fileList(page, { kind: 'settings', accept: '.qzs', upload: 'Add settings files', empty: 'No saved settings yet.',
        actions: (file, title) => h('button', { 'data-live': '', onclick: () => loadSettingsFile('settings', file, title) }, 'Load') });
    return list;
}

// ---- history --------------------------------------------------------------------------------------------------------

function historyPage(page) {
    const list = h('ul', { class: 'rows' });
    const date = h('input', { type: 'date', 'aria-label': 'Day', onchange: load });
    const streak = h('p', { class: 'muted' });
    page.append(h('div', { class: 'column' }, streak, h('div', { class: 'bar' }, date,
        h('button', { onclick: () => { date.value = ''; load(); } }, 'All days'),
        uploadButton('Import FIT files', 'fit', '.fit', () => setTimeout(load, 1500))), list));
    let timer = null;
    async function load() {
        clearTimeout(timer);
        const found = await run('history', { date: date.value });
        if (!found || !list.isConnected) return;
        if (found.loading) timer = setTimeout(load, 1500);
        streak.textContent = found.currentStreak + ' day streak, longest ' + found.longestStreak + '. ' + found.streakMessage;
        list.replaceChildren(...found.rows.map((row) => h('li', {},
            h('div', { class: 'what' }, row.title || 'Workout', h('small', {}, [row.date, row.duration, (Number(row.distance) * (app.state.miles_unit ? 0.621371 : 1)).toFixed(2) + (app.state.miles_unit ? ' mi' : ' km'), Math.round(Number(row.calories)) + ' kcal'].filter(Boolean).join(' · '))),
            h('button', { class: 'main', 'data-live': '', onclick: () => { location.hash = 'workout/' + row.id; } }, 'Open'),
            h('button', { 'data-live': '', onclick: async () => {
                const file = await run('history_download', { workout: Number(row.id) });
                if (file) save(file.name, file.data);
            } }, 'Download FIT'),
            h('button', { class: 'danger', 'data-live': '', onclick: async () => {
                if (await confirmed({ title: 'Delete the workout?', text: (row.title || 'Workout') + ', ' + row.date, yes: 'Delete', danger: true }) &&
                    await run('history_delete', { workout: Number(row.id) })) load();
            } }, 'Delete'))));
        if (!found.rows.length) list.append(h('li', {}, found.loading ? 'Loading…' : 'No workouts here yet.'));
    }
    load();
    return { again: true, close: () => clearTimeout(timer) };
}

async function workoutPage(page, id) {
    const found = await run('history_open', { workout: Number(id) });
    if (!found || !page.isConnected) return {};
    frame(page, '/previewchart/chart.htm', h('button', { onclick: () => { location.hash = 'history'; } }, 'Back to the history'),
        found.program ? h('button', { 'data-live': '', onclick: async () => {
            if (await run('history_load', { workout: Number(id) })) {
                toast('Program has been loaded correctly. Press start to begin!');
                location.hash = '';
            }
        } }, 'Run this workout again') : null,
        h('button', { 'data-live': '', onclick: () => run('history_garmin', { workout: Number(id) }) }, 'Upload to Garmin'));
    return {};
}

// ---- settings -------------------------------------------------------------------------------------------------------

let catalog = null;
let restartNeeded = false;

// Stored in km/h, km, kg: shown in miles and pounds when those are chosen, as in the app
function unitOf(key, values) {
    const miles = values.miles_unit === true;
    if (key === 'weight') return miles && values.weight_kg_unit !== true ? { factor: 2.20462, name: 'lb' } : { factor: 1, name: 'kg' };
    if (key === 'height') return { factor: 1, name: 'cm' };
    if (key === 'autolap_distance') return miles ? { factor: 0.621371, name: 'mi' } : { factor: 1, name: 'km' };
    if (['treadmill_speed_max', 'treadmill_speed_min', 'treadmill_step_speed', 'peloton_treadmill_walking_min_speed',
        'peloton_treadmill_running_min_speed'].includes(key) || (key.startsWith('tile_preset_speed_') && key.endsWith('_value')))
        return miles ? { factor: 0.621371, name: 'mph' } : { factor: 1, name: 'km/h' };
    return { factor: 1, name: '' };
}

async function settingsPage(page, target) {
    if (!catalog) catalog = await (await fetch('settings-catalog.json')).json();
    const data = await run('settings');
    if (!data || !page.isConnected) return { again: true };

    // ui_modern is about the window of the desktop app
    const visible = catalog.settings.filter((s) => s.visible && s.control !== 'virtualOption' && s.key !== 'ui_modern');
    const virtual = catalog.virtualSettings.filter((s) => s.visible);
    const byKey = new Map(visible.map((s) => [s.key, s]));
    const valueOf = (s) => (s.key in data.values ? data.values[s.key] : s.defaultValue);
    const children = new Map();
    for (const s of [...visible, ...virtual]) {
        if (!children.has(s.parent)) children.set(s.parent, []);
        children.get(s.parent).push(s);
    }
    // the groups inside a group, by name; the groups with no parent are the entries at the left
    const nodes = catalog.legacyHierarchy.nodes;
    const nodeByKey = new Map(nodes.map((n) => [n.key, n]));
    const inner = (name) => nodes.filter((n) => n.parent && nodeByKey.get(n.parent).name === name).map((n) => n.name);
    const filled = (name) => children.has(name) || inner(name).some(filled);
    const top = nodes.filter((n) => !n.parent).map((n) => n.name)
        .concat([...children.keys()].filter((name) => !byKey.has(name) && !nodes.some((n) => n.name === name)))
        .filter((name, i, all) => filled(name) && all.indexOf(name) === i);

    const banner = h('div', { class: 'card bar', hidden: !restartNeeded }, h('div', { style: 'flex:1' }, 'Some changes apply after a restart.'),
        h('button', { class: 'main', 'data-live': '', onclick: restart }, 'Restart now'));
    const search = h('input', { type: 'search', placeholder: 'Search all settings', 'aria-label': 'Search all settings', oninput: () => draw() });
    const select = h('select', { class: 'group-select', 'aria-label': 'Group', onchange: () => { search.value = ''; current = select.value; draw(); } },
        top.map((name) => h('option', { value: name }, name)));
    const groups = h('div', { class: 'groups' }, top.map((name) => h('button', { onclick: () => { search.value = ''; current = name; draw(); } }, name)));
    const content = h('div', {});
    let current = top.includes('Treadmill Options') ? 'Treadmill Options' : top[0];
    page.append(h('div', { class: 'settings' }, groups, h('div', {}, banner, h('div', { class: 'bar' }, search,
        h('button', { onclick: () => { location.hash = 'backups'; } }, 'Save or load a file')), select, content)));

    const changed = (s) => { if (s.restartRequired) { restartNeeded = true; banner.hidden = false; } };
    async function store(s, value, error) {
        error.textContent = '';
        const args = { key: s.key, value };
        try {
            try {
                await ask('set', args);
            } catch (problem) {
                if (problem.message !== 'sure') throw problem;
                if (!await confirmed({ title: 'Allow more than 20 km/h?', text: 'The treadmill could then go as fast as ' + value.toFixed(1) + ' km/h, in workouts too.', yes: 'Allow', danger: true })) return false;
                await ask('set', Object.assign(args, { sure: true }));
            }
        } catch (problem) {
            error.textContent = problem.message;
            return false;
        }
        data.values[s.key] = value;
        changed(s);
        return true;
    }

    function row(s, withParent) {
        const id = 'set-' + s.key;
        const error = h('p', { class: 'error', role: 'alert' });
        const secret = data.secrets.includes(s.key);
        const unit = unitOf(s.key, data.values);
        const number = s.qmlType !== 'string' && s.qmlType !== 'bool';
        const nested = h('div', { class: 'children' });
        let control;
        let show = () => {};
        if (Array.isArray(s.options)) { // a choice that sets one of several settings
            const chosen = () => Math.max(0, s.options.findIndex((o) => o.sets && data.values[o.sets] === true));
            control = h('select', { id }, s.options.map((o, i) => h('option', { value: String(i) }, o.label)));
            show = () => { control.value = String(chosen()); };
            control.addEventListener('change', async () => {
                const wanted = Number(control.value);
                for (let i = 0; i < s.options.length; i++)
                    if (s.options[i].sets) await store({ key: s.options[i].sets, restartRequired: s.restartRequired }, i === wanted, error);
                show();
            });
        } else if (s.control === 'switch') {
            control = h('input', { id, type: 'checkbox' });
            show = () => { control.checked = valueOf(s); };
            control.addEventListener('change', async () => {
                await store(s, control.checked, error);
                show();
                drawNested();
            });
        } else if (s.control === 'select') {
            const values = (s.options.source === 'expression' ? data.lists[s.options.expression] || [] : s.options.values).map(String);
            const labels = s.options.labels || values;
            control = h('select', { id });
            show = () => {
                const now = String(valueOf(s));
                const all = values.includes(now) ? values : [now, ...values];
                control.replaceChildren(...all.map((v) => h('option', { value: v, selected: v === now }, values.includes(v) ? labels[values.indexOf(v)] : v)));
            };
            control.addEventListener('change', async () => {
                // the list of devices shows the signal after the name: "Name (-60 dBm)"
                let value = control.value;
                if (s.options.expression === 'rootItem.bluetoothDevices' && value.endsWith(')') && value.includes(' (-'))
                    value = value.substring(0, value.lastIndexOf(' (-'));
                await store(s, number ? Number(value) : value, error);
                show();
            });
        } else {
            const keys = s.key.startsWith('shortcut_');
            control = h('input', { id, type: secret ? 'password' : number ? 'number' : 'text', step: 'any', autocomplete: 'off',
                placeholder: secret ? (data.secretsSet.includes(s.key) ? 'Saved. Type to replace' : 'Not set') : keys ? 'Click, then press the keys' : '' });
            const text = () => (number ? String(Math.round(valueOf(s) * unit.factor * 1000) / 1000) : secret ? '' : valueOf(s));
            show = () => { control.value = text(); };
            const put = async () => {
                if (control.value === text()) return;
                if (number && (control.value.trim() === '' || !Number.isFinite(Number(control.value)))) {
                    error.textContent = 'Enter a number';
                    return;
                }
                const saved = await store(s, number ? Number(control.value) / unit.factor : control.value, error);
                if (saved && secret) {
                    delete data.values[s.key];
                    control.placeholder = 'Saved. Type to replace';
                }
                if (saved) toast('Setting saved!');
                if (saved || !error.textContent) show();
            };
            control.addEventListener('change', put);
            if (keys) control.addEventListener('keydown', (event) => {
                if (event.key === 'Tab') return;
                event.preventDefault();
                const pressed = event.key === 'Backspace' ? '' : shortcutText(event);
                if (pressed || event.key === 'Backspace') {
                    control.value = pressed;
                    put();
                }
            });
        }
        const draw = show;
        show = () => {
            draw();
            drawReset();
        };
        const reset = secret || Array.isArray(s.options) ? null : h('button', { class: 'reset', onclick: async () => {
            if (await store(s, s.defaultValue, error)) {
                show();
                drawNested();
            }
        } }, 'Default');
        const drawReset = () => { if (reset) reset.hidden = valueOf(s) === s.defaultValue; };
        const drawNested = () => nested.replaceChildren(...(s.control === 'switch' && valueOf(s) ? (children.get(s.key) || []).map((c) => row(c)) : []));
        show();
        if (!withParent) drawNested();
        return h('div', { class: 'setting' }, h('div', { class: 'line' },
            h('label', { for: id }, s.name + (unit.name ? ' (' + unit.name + ')' : ''), withParent ? h('span', { class: 'muted' }, ' · ' + withParent) : null), control, reset),
        error, s.description ? h('p', {}, s.description) : null, nested);
    }

    function group(name) {
        const box = [];
        for (const s of children.get(name) || []) box.push(row(s));
        for (const sub of inner(name).filter(filled)) {
            // built when it is opened: there are hundreds of settings
            const part = h('details', {}, h('summary', {}, sub));
            part.addEventListener('toggle', () => { if (part.open && part.childElementCount === 1) part.append(...group(sub)); });
            box.push(part);
        }
        return box;
    }

    function draw() {
        const words = search.value.trim().toLowerCase();
        select.value = current;
        [...groups.children].forEach((b) => b.classList.toggle('current', !words && b.textContent === current));
        if (!words) {
            content.replaceChildren(h('div', { class: 'card' }, h('h2', {}, current), ...group(current)));
            return;
        }
        const parentName = (s) => (byKey.has(s.parent) ? byKey.get(s.parent).name : s.parent);
        const found = [...visible, ...virtual].filter((s) => [s.name, parentName(s), s.key, s.description || ''].join(' ').toLowerCase().includes(words));
        content.replaceChildren(h('div', { class: 'card' }, h('h2', {}, found.length === 1 ? '1 setting' : found.length + ' settings'),
            ...found.slice(0, 60).map((s) => row(s, parentName(s))), found.length > 60 ? h('p', { class: 'muted' }, 'Type more to see the others.') : ''));
    }
    if (target) search.value = target;
    draw();
    return {};
}

// ---- the rest -------------------------------------------------------------------------------------------------------

function setupPage(page) {
    const box = h('div', { class: 'column' });
    page.append(box);
    const titles = { trainer: 'Treadmill', sensors: 'Sensors', virtual: 'Shown to Zwift and other apps', connections: 'Connections', previous: 'Used before' };
    let last = '';
    const draw = async (rows) => {
        if (!rows || JSON.stringify(rows) === last) return;
        last = JSON.stringify(rows);
        const sections = [...new Set(rows.map((r) => r.section))];
        box.replaceChildren(...sections.map((section) => h('div', { class: 'card' }, h('h2', {}, titles[section] || section[0].toUpperCase() + section.substring(1)),
            h('ul', { class: 'rows' }, rows.filter((r) => r.section === section).map((r) => h('li', { style: 'background:none;padding:4px 0' },
                h('div', { class: 'what' }, [r.role, r.name].filter(Boolean).join(': '), h('small', { class: 'level-' + r.level }, r.state)),
                r.key ? h('button', { onclick: () => { location.hash = 'settings/' + r.key; } }, 'Setting') : null,
                r.id ? h('button', { onclick: async () => draw(await run('setup_forget', { name: r.id })) }, 'Remove') : null))))));
    };
    const load = () => ask('setup', { shown: true }).then(draw).catch(() => {});
    load();
    const timer = setInterval(load, 2000);
    return { close: () => { clearInterval(timer); ask('setup', { shown: false }).catch(() => {}); } };
}

function chartsPage(page) {
    if (running()) frame(page, '/chartjs/treadmillchartlive.htm');
    else frame(page, '/chartjs/chart.htm');
    return {};
}

async function accountsPage(page) {
    const accounts = await run('call', { name: 'accounts' });
    if (!accounts || !page.isConnected) return { again: true };
    const pelotonBox = h('div', {});
    page.append(h('div', { class: 'column' },
        h('div', { class: 'card' }, h('h2', {}, 'Garmin Connect'), h('p', { class: 'muted' }, accounts.garmin ? 'Email and password are set.' : 'Set your email and password first.'),
            h('div', { class: 'bar' }, h('button', { onclick: () => { location.hash = 'settings/garmin'; } }, 'Garmin settings'),
                h('button', { class: 'main', 'data-live': '', onclick: () => run('call', { name: 'garmin_connect_login' }) }, 'Sign in'),
                h('button', { 'data-live': '', onclick: () => run('call', { name: 'garmin_connect_logout' }) }, 'Sign out'))),
        h('div', { class: 'card' }, h('h2', {}, 'Peloton'), h('p', { class: 'muted' }, accounts.peloton ? 'Signed in.' : 'Not signed in.'),
            h('div', { class: 'bar' }, accounts.peloton ? h('button', { 'data-live': '', onclick: () => run('call', { name: 'peloton_logout' }).then(openPage) }, 'Sign out')
                : h('button', { class: 'main', 'data-live': '', onclick: () => run('call', { name: 'peloton_connect_clicked' }) }, 'Sign in')), pelotonBox)));
    const address = h('input', { type: 'text', placeholder: 'https://www.qzfitness.com/peloton/callback?…', 'aria-label': 'Address' });
    const link = h('a', { target: '_blank', rel: 'noopener noreferrer' }, 'Open the Peloton sign-in page');
    const steps = [h('p', {}, link), h('p', {}, 'After signing in, copy the address of the page you land on and paste it here:'),
        h('div', { class: 'bar' }, address, h('button', { 'data-live': '', onclick: () => run('peloton_address', { address: address.value.trim() }) }, 'Finish'))];
    const update = (state) => {
        const url = state.getPelotonAuthUrl || '';
        if (url.startsWith('https://') && !accounts.peloton) {
            link.href = url;
            if (!pelotonBox.childElementCount) pelotonBox.append(...steps);
        } else {
            pelotonBox.replaceChildren();
        }
    };
    if (app.state) update(app.state);
    return { update };
}

function aboutPage(page) {
    const link = (text, url) => h('li', {}, h('a', { href: url, target: '_blank', rel: 'noopener noreferrer' }, text));
    page.append(h('div', { class: 'column' }, h('div', { class: 'card' }, h('h2', {}, 'Zwift Bridge'),
        h('p', {}, 'Built from QDomyos-Zwift by Roberto Viola and its contributors, free software under the GPL version 3.'),
        h('p', { class: 'muted' }, 'Version ' + app.about.version + (app.about.commit ? ', build ' + app.about.commit : '') + (app.about.built ? ', ' + app.about.built + ' UTC' : ''))),
    h('ul', { class: 'rows' }, link('Guide', 'https://robertoviola.cloud/qdomyos-zwift-guide/'),
        link('Community', 'https://www.facebook.com/groups/149984563348738'), link('Source code of QDomyos-Zwift', 'https://github.com/cagnulein/qdomyos-zwift'))));
    return {};
}

const pages = {
    home: { title: 'Zwift Bridge', open: homePage },
    workouts: { title: 'Open Train Program', open: workoutsPage },
    editor: { title: 'Workout Editor', open: (page) => { frame(page, '/workouteditor/index.html'); return {}; } },
    gpx: { title: 'Open GPX', open: gpxPage },
    charts: { title: 'Charts', open: chartsPage },
    map: { title: 'Map', open: (page) => { frame(page, '/maps2d/maps.htm'); return {}; } },
    history: { title: 'Workouts History', open: historyPage },
    workout: { title: 'Workout', open: workoutPage },
    settings: { title: 'Settings', open: settingsPage },
    profiles: { title: 'Profile', open: profilesPage },
    backups: { title: 'Settings files', open: backupsPage },
    setup: { title: 'Current setup', open: setupPage },
    accounts: { title: 'Accounts', open: accountsPage },
    about: { title: 'Help and credits', open: aboutPage },
};

function drawMenu() {
    const entry = (name) => h('button', { class: app.page && app.page.name === name ? 'current' : '', onclick: () => {
        showMenu(false);
        location.hash = name === 'home' ? '' : name;
    } }, name === 'home' ? 'Home' : pages[name].title);
    const action = (text, act) => h('button', { 'data-live': '', disabled: !app.online, onclick: () => { showMenu(false); act(); } }, text);
    $('menu').replaceChildren(h('div', { class: 'profile' }, 'Profile: ' + (app.state ? app.state.profileName : '')), entry('home'),
        h('h2', {}, 'Workout'), entry('workouts'), entry('editor'), entry('gpx'), entry('charts'), app.state && app.state.mapsVisible ? entry('map') : '', entry('history'),
        action('Save FIT File', async () => { if (await run('call', { name: 'fit_save_clicked' })) toast('Saved to the history'); }),
        action('Save GPX File', async () => { if (await run('call', { name: 'gpx_save_clicked' })) toast('Saved in the app folder on the server'); }),
        h('h2', {}, 'App'), entry('settings'), entry('profiles'), entry('setup'), entry('accounts'), entry('about'), action('Restart', restart));
}

function showMenu(open) {
    if (open) drawMenu();
    $('menu').hidden = !open;
    $('menu-shade').hidden = !open;
    $('menu-button').setAttribute('aria-expanded', String(open));
    if (open) $('menu').querySelector('button').focus();
}

let opening = 0;
async function openPage() {
    const [wanted, argument] = location.hash.substring(1).split('/');
    const name = pages[wanted] ? wanted : 'home';
    if (app.page && app.page.close) app.page.close();
    const turn = ++opening;
    const page = h('main', { id: 'page' });
    $('page').replaceWith(page);
    $('title').textContent = pages[name].title;
    document.title = name === 'home' ? 'Zwift Bridge' : pages[name].title + ' - Zwift Bridge';
    $('edit-button').hidden = name !== 'home';
    if (name !== 'home') setEditing(false);
    app.page = { name };
    const opened = (await pages[name].open(page, argument && decodeURIComponent(argument))) || {};
    if (turn !== opening) {
        if (opened.close) opened.close();
        return;
    }
    app.page = Object.assign({ name }, opened);
    if (app.state) showState(app.state);
    setOnline(app.online);
}

function setEditing(on) {
    app.editing = on;
    $('edit-button').textContent = on ? 'Done' : '✎';
    $('edit-button').setAttribute('aria-pressed', String(on));
    if (app.state && app.page && app.page.update) app.page.update(app.state);
}

$('menu-button').addEventListener('click', () => showMenu($('menu').hidden));
$('menu-shade').addEventListener('click', () => showMenu(false));
$('run-chip').addEventListener('click', () => { location.hash = ''; });
$('edit-button').addEventListener('click', () => setEditing(!app.editing));
document.addEventListener('keydown', (event) => { if (event.key === 'Escape' && !$('menu').hidden) showMenu(false); });
window.addEventListener('hashchange', openPage);
connect();
