// Unit tests for the web pages' own functions. No packages needed: node --test "tests/web/*.test.mjs"
import { test } from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import { readFileSync } from 'node:fs';

const web = new URL('../../bin/xScheduleWeb/', import.meta.url);

// The scripts are plain globals. jQuery is a stand-in that accepts every call and does nothing.
function load(...files) {
    const q = new Proxy(function() {}, { get: () => () => q, apply: () => q });
    const window = { location: { search: '' }, addEventListener() {} };
    const context = vm.createContext({ $: q, jQuery: q, document: {}, window, console });
    for (const f of files) vm.runInContext(readFileSync(new URL(f, web), 'utf8'), context, { filename: f });
    return context;
}

test('white text on dark Nav Colors, dark text on light ones', () => {
    const { isLightColor } = load('js/core.js');
    assert.equal(isLightColor('rgb(0, 72, 0)'), false); // the default
    assert.equal(isLightColor('rgb(0, 0, 0)'), false);
    assert.equal(isLightColor('rgb(217, 83, 79)'), false); // Bootstrap's red
    assert.equal(isLightColor('rgb(255, 255, 255)'), true);
    assert.equal(isLightColor('rgba(255, 224, 138, 0.9)'), true);
    assert.equal(isLightColor('rgb(0, 255, 0)'), true);
    assert.equal(isLightColor(''), false);
    assert.equal(isLightColor(undefined), false);
});

test('the end of the schedule is not "undefined" while nothing plays', () => {
    const { endTimeText } = load('js/core.js');
    assert.equal(endTimeText(undefined), 'Not Scheduled');
    assert.equal(endTimeText('N/A'), 'Not Scheduled');
    assert.equal(endTimeText('2026-12-24 22:00'), 'End Time: 2026-12-24 22:00');
});

test('the page of the table that holds a row', () => {
    const { pageOfRow } = load('js/core.js');
    assert.equal(pageOfRow(0, 10), 0);
    assert.equal(pageOfRow(9, 10), 0);
    assert.equal(pageOfRow(10, 10), 1);
    assert.equal(pageOfRow(29, 25), 1);
    assert.equal(pageOfRow(29, -1), 0); // all rows on one page
});

test('page addresses keep names with special characters', () => {
    const { pageUrl } = load('js/pageNavigation.js');
    assert.equal(pageUrl('page', 'home'), 'index.html?page=home');
    assert.equal(pageUrl('page', 'home', ''), 'index.html?page=home');
    assert.equal(pageUrl('plugin', 'Not So Big Buttons'), 'index.html?plugin=Not%20So%20Big%20Buttons');
    const name = 'Fish & Chips = 100%';
    assert.equal(new URLSearchParams(pageUrl('page', 'playlists', name).split('?')[1]).get('args'), name);
});

test('a link loads its page here, but leaves new tabs to the browser', () => {
    const c = load('js/pageNavigation.js');
    const shown = [];
    c.updatePage = (...page) => shown.push(page.join());
    assert.equal(c.followPageLink({}, 'page', 'calendar'), false);
    assert.deepEqual(shown, ['page,calendar,']);
    for (const key of ['ctrlKey', 'metaKey', 'shiftKey']) {
        let stopped = false; // or Bootstrap's menu handler on the Playlists link cancels the new tab
        const event = { [key]: true, stopPropagation: () => { stopped = true; } };
        assert.equal(c.followPageLink(event, 'page', 'playlists'), true);
        assert.equal(stopped, true);
    }
    assert.equal(shown.length, 1);
});

test('SMS page: one plain line when the messages cannot be loaded', () => {
    const { smsProblemText, populateSMS } = load('Plugins/SMS/js/sms.js');
    assert.equal(smsProblemText({ result: 'ok' }), '');
    assert.equal(smsProblemText({ messages: [] }), '');
    assert.match(smsProblemText({ result: 'failed', message: 'Unknown request type or plugin not running.' }), /^The SMS plugin is not running/);
    assert.equal(smsProblemText({ result: 'failed', message: 'no answer from xSchedule' }), 'The messages could not be loaded: no answer from xSchedule');
    assert.equal(populateSMS.showsFailure, true); // so webSocket.js shows no message of its own
});

// connection.js with a socket and a clock of its own
function loadConnection() {
    const c = load('js/connection.js');
    c.now = 1000000;
    vm.runInContext('Date.now = () => now; lastNews = lastSocketNews = now;', c);
    c.sent = [];
    c.said = [];
    c.refreshed = 0;
    c.socket = { readyState: 1, send: (text) => c.sent.push(JSON.parse(text)), refresh: () => c.refreshed++ };
    c.notification = (text) => c.said.push(text);
    return c;
}

test('the connection counts as lost without news for 4 seconds, also when the web socket still looks open', () => {
    const c = loadConnection();
    c.now += 4000;
    assert.equal(c.connectionLost(), false);
    assert.equal(c.socketAlive(), true);
    c.now += 1;
    assert.equal(c.connectionLost(), true);
    assert.equal(c.socketAlive(), false);
    c.checkConnection();
    assert.equal(c.refreshed, 1);

    // answers by request: connected, but commands must not go to the silent socket
    c.heardFromServer({ status: 'idle' }, false);
    assert.equal(c.connectionLost(), false);
    assert.equal(c.socketAlive(), false);
    c.heardFromServer({ status: 'idle' }, true);
    assert.equal(c.socketAlive(), true);
});

test('a command says until when it counts, on the clock of the xSchedule computer', () => {
    const c = loadConnection();
    c.sendSocketCommand('Stop all now');
    assert.deepEqual(c.sent[0], { Type: 'Command', Command: 'Stop all now' }); // no status yet
    c.heardFromServer({ status: 'idle', time: '2026-12-31 23:59:55' }, true);
    c.now += 2000;
    c.sendSocketCommand('PressButton', 'id:3', '', 'token');
    assert.deepEqual(c.sent[1], { Type: 'Command', Command: 'PressButton', Pass: 'token', Parameters: 'id:3', Reference: '', NotAfter: '2027-01-01 00:00:07' });
});

test('commands without an answer are named when the connection is lost', () => {
    const c = loadConnection();
    c.sendSocketCommand('Pause');
    c.sendSocketCommand('Set volume to', 50);
    c.sendSocketCommand('Set volume to', 60);
    c.heardFromServer({ result: 'ok', command: 'Pause' }, true);
    c.now += 5000;
    c.checkConnection();
    c.checkConnection();
    assert.equal(c.said.length, 1);
    assert.match(c.said[0], /"Set volume to" may not have arrived/);
});

// core.js with it, and requests that wait in c.asked for an answer
function loadCommands() {
    const c = loadConnection();
    vm.runInContext(readFileSync(new URL('js/pageNavigation.js', web), 'utf8'), c);
    vm.runInContext(readFileSync(new URL('js/core.js', web), 'utf8').replace(/^function notification\(/m, 'function realNotification('), c);
    c.asked = [];
    c.$ = Object.assign(() => new Proxy(function() {}, { get: () => () => c.$() }), { ajax: (request) => c.asked.push(request) });
    c.updateNavStatus = () => {};
    return c;
}

test('dragging a slider without a connection gives one message, not one for each step', () => {
    const c = loadCommands();
    c.now += 5000;
    c.checkConnection();
    for (let i = 0; i < 12; i++, c.now += 200) c.runCommand('Set volume to', i);
    c.runCommand('Stop all now');
    assert.equal(c.sent.length, 0);
    assert.equal(c.said.length, 2);
    assert.match(c.said[0], /"Set volume to" was not sent/);
    c.now += 5000; // that message is gone, so the next press must say something again
    c.runCommand('Stop all now');
    assert.equal(c.said.length, 3);
});

test('a command right after the phone wakes up asks first, and goes out when xSchedule answers', () => {
    const c = loadCommands();
    c.now += 60000;
    c.runCommand('Pause');
    assert.equal(c.said.length, 0);
    assert.match(c.asked[0].url, /GetPlayingStatus/);
    c.asked[0].success({ status: 'playing' });
    assert.match(c.asked[1].url, /^\/xScheduleCommand\?Command=Pause/);
    c.now += 60000;
    c.runCommand('Pause');
    c.asked[2].error();
    assert.equal(c.asked.length, 3);
    assert.match(c.said[0], /"Pause" was not sent/);
});

test('an alert is not written again with the same text', () => {
    const c = loadConnection();
    const element = { textContent: '' };
    let written = 0;
    const text = (t) => { element.textContent = t; written++; };
    c.$ = () => ({ toggle() {}, text, filter: (f) => ({ text: (t) => { if (f.call(element)) text(t); } }) });
    c.now += 5000;
    c.checkConnection();
    c.now += 1000;
    c.checkConnection();
    assert.match(element.textContent, /^No connection to xSchedule/);
    assert.equal(written, 1);
});

test('SMS page and games: nothing goes to a dead web socket', () => {
    const c = loadCommands();
    c.socket.addEventListener = () => {};
    c.document.createElement = () => ({ setAttribute() {} });
    for (const f of ['Plugins/SMS/js/sms.js', 'js/xyzzy.js', 'js/xyzzy2.js']) {
        vm.runInContext(readFileSync(new URL(f, web), 'utf8'), c, { filename: f });
    }
    c.AllowMessage('100', true, 0);
    assert.equal(c.sent[0].Command, 'ModerateSMS');
    c.AMR({ result: 'ok', reference: 'AMR' });
    c.AllowMessage('100', true, 0);
    c.now += 5000;
    c.checkConnection();
    const before = c.sent.length;
    assert.equal(c.said.length, 1);
    assert.match(c.said[0], /"Allow" may not have arrived/);
    c.AllowMessage('100', false, 0);
    c.xyzzyCommand('l');
    c.xyzzy2Command('l');
    c.xyzzyCommand('close');
    assert.equal(c.sent.length, before);
    assert.match(c.said[1], /"Suppress" was not sent/);
    assert.match(c.said[2], /the game has to wait/);
    assert.equal(c.said.length, 3);
});

test('a page asks nothing now and then while the connection is lost', () => {
    const c = loadConnection();
    vm.runInContext(readFileSync(new URL('js/pageNavigation.js', web), 'utf8'), c);
    let asked = 0, tick;
    c.window.setInterval = (fn) => { tick = fn; };
    c.pageSetInterval(() => asked++, 3000);
    tick();
    c.now += 5000;
    tick();
    assert.equal(asked, 1);
});

test('stored settings that cannot be read: the defaults, also when they cannot be saved', () => {
    const c = loadCommands();
    c.populateSideBar = c.window.scrollTo = () => {};
    c.populateUI = () => { c.shown = c.uiSettings.webName; };
    for (const stored of ['{broken', { result: 'failed', message: '' }]) {
        c.asked = [];
        c.shown = '';
        c.loadUISettings();
        c.asked[0].success(stored);
        assert.match(c.asked[1].url, /Command=Store/);
        c.asked[1].success({ result: 'failed', message: 'Unable to create file' });
        assert.equal(c.shown, 'xLights Scheduler');
    }
    c.asked = [];
    c.loadUISettings();
    c.asked[0].success('{"webName":"Our Lights"}');
    assert.equal(c.shown, 'Our Lights');
    // but a reset that fails leaves everything as it was
    c.asked = [];
    c.loadUISettings(true);
    c.asked[0].success('{"webName":"Our Lights"}');
    c.asked[1].success({ result: 'failed', message: 'Unable to create file' });
    assert.equal(c.uiSettings.webName, 'Our Lights');
});

test('the eye: off is normal while nothing plays, and the page says when it was switched off by hand', () => {
    const { lightsState } = load('js/toggleButtons.js');
    const state = (status, on, auto) => lightsState({ status, outputtolights: String(on), autooutputtolights: String(auto) });
    assert.match(state('playing', true, true).classes, /btn-success/);
    assert.match(state('idle', false, true).classes, /btn-default/);
    assert.equal(state('idle', false, true).warning, '');
    assert.match(state('playing', false, true).classes, /btn-danger/);
    assert.match(state('playing', false, false).classes, /btn-danger/);
    assert.match(state('playing', false, false).warning, /The show plays dark/);
    assert.match(state('idle', false, false).warning, /next show will play dark/);
    assert.match(state('idle', true, false).title, /automatic/);
});

test('only the answer to the last question counts, and none after another page is shown', () => {
    const { onlyLatest, clearPageScope } = load('js/pageNavigation.js');
    const shown = [];
    const january = onlyLatest('calendar', (x) => shown.push(x));
    const february = onlyLatest('calendar', (x) => shown.push(x));
    const other = onlyLatest('list', (x) => shown.push(x));
    february('February');
    january('January');
    other('list');
    assert.deepEqual(shown, ['February', 'list']);
    const old = onlyLatest('calendar', (x) => shown.push(x));
    clearPageScope();
    onlyLatest('calendar', () => {});
    old('old');
    assert.equal(shown.length, 2);
});

test('settings are "saved" only when the server says so', () => {
    const c = load('js/core.js');
    const said = [];
    let stored = 0;
    let answer = { result: 'failed', message: 'Unable to create file' };
    c.$ = { ajax: (request) => request.success(answer) };
    c.notification = (text, color) => said.push(color + ' ' + text);
    c.storeKey('uiSettings', '{}', '', () => stored++);
    assert.deepEqual(said, ['danger Saving failed: Unable to create file']);
    assert.equal(stored, 0);
    answer = { result: 'ok' };
    c.storeKey('uiSettings', '{}', '', () => stored++);
    assert.equal(said[1], 'success Settings Saved');
    assert.equal(stored, 1);
});

test('login waits for the address that goes into the hash', () => {
    const c = load('js/login.js');
    const asked = [];
    c.$ = Object.assign(() => [{ value: 'secret' }], { ajax: (request) => asked.push(request) });
    c.MD5 = (text) => 'hash of ' + text;
    c.loginSubmit();
    assert.equal(asked.length, 1);
    assert.match(asked[0].url, /GetPlayingStatus/);
    asked[0].success({ result: 'not logged in', ip: '192.0.2.7' });
    assert.equal(asked[1].url, '/xScheduleLogin?Credential=hash of 192.0.2.7secret');
    c.loginSubmit(); // known now
    assert.equal(asked.length, 3);
});

test('Test page: what is on, and no list of models', () => {
    const { rangeKeys, rangesText, modelsIn } = load('js/pageNavigation.js', 'Plugins/Test/js/test.js');
    assert.equal(rangeKeys({ overlaychannels: [{ startchannel: '1', channels: '300' }] }).join(), '1,300');
    assert.equal(rangeKeys({}).length, 0);
    assert.equal(rangesText(0, 0), 'Nothing is switched on.');
    assert.match(rangesText(1, 0), /^Switched on: 1 model\. This stays on during the show/);
    assert.match(rangesText(2, 1), /^Switched on: 2 models and 1 other channel range\./);
    assert.equal(modelsIn('{"models":[{"name":"Tree"}]}').length, 1);
    assert.equal(modelsIn('{"result":"failed","message":"File does not exist"}').length, 0);
    assert.equal(modelsIn('').length, 0);
});

test('guest page: a message from the server is shown as text', () => {
    const html = readFileSync(new URL('guestbuttons.html', web), 'utf8');
    const code = html.match(/function notification\([\s\S]*?\n\t}/)[0];
    const shown = [];
    const $ = () => ({ text: (t) => ({ html: () => t.replace(/&/g, '&amp;').replace(/</g, '&lt;') }) });
    $.notify = (options) => shown.push(options.message);
    const context = vm.createContext({ $ });
    vm.runInContext(code, context);
    context.notification('Failed: <img src=x>', 'danger', '0');
    assert.deepEqual(shown, ['Failed: &lt;img src=x>']);
});
