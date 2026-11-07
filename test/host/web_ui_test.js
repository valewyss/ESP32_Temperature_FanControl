const assert = require('assert');
const fs = require('fs');
const vm = require('vm');

const elements = new Map();
function element(id) {
    if (!elements.has(id)) {
        elements.set(id, {
            id, value: '', style: {}, classList: { add() {} },
            addEventListener(name, callback) { this[name] = callback; },
            appendChild() {}
        });
    }
    return elements.get(id);
}

const listeners = {};
const requests = [];
const alerts = [];
const data = {
    mqttConnected: false, activeSensorCount: 2, fanSpeed: 0,
    fan1RPM: 0, fan2RPM: 0, manualMode: false, manualFanSpeed: 0,
    fanMinTemp: 25, fanMaxTemp: 40, fanMinSpeed: 0,
    fanAutoIntervalSeconds: 60, mqttEnabled: false, mqttBroker: 'broker',
    mqttPort: 1883, mqttUser: '', mqttTopicPrefix: 'esp/rack',
    ipAddress: '127.0.0.1', uptime: 0, temp1: 25, temp2: 25
};
const context = {
    window: { addEventListener() {} },
    document: {
        activeElement: { id: '' },
        getElementById: element,
        createElement: () => ({ classList: { add() {} } }),
        addEventListener(name, callback) { listeners[name] = callback; }
    },
    fetch: async (url, options) => {
        requests.push({ url, options });
        return { json: async () => url === '/api/data' ? data : { success: true } };
    },
    alert: message => alerts.push(message),
    console
};
vm.createContext(context);
vm.runInContext(fs.readFileSync('data/script.js', 'utf8'), context);
listeners.DOMContentLoaded();
context.updateUI(data);

assert.strictEqual(element('fanAutoIntervalSeconds').value, 60);
assert.strictEqual(element('fanMinSpeed').value, 0);

element('fanAutoIntervalSeconds').value = '120';
element('fanAutoIntervalSeconds').input();
context.updateUI(data);
assert.strictEqual(element('fanAutoIntervalSeconds').value, '120');

(async () => {
    await context.saveFanConfig();
    const request = requests.find(item => item.url === '/api/config');
    const body = JSON.parse(request.options.body);
    assert.strictEqual(body.fanAutoIntervalSeconds, 120);
    assert.strictEqual(body.fanMinSpeed, 0);

    for (const invalid of ['', '1', '3601', '2.5']) {
        const previousRequests = requests.length;
        element('fanAutoIntervalSeconds').value = invalid;
        await context.saveFanConfig();
        assert.strictEqual(requests.length, previousRequests);
        assert.match(alerts[alerts.length - 1], /between 2 and 3600/);
    }
})().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
