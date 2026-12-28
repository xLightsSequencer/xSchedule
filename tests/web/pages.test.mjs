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
