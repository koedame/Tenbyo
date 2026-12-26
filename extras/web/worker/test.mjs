// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { mock, test } from 'node:test';
import worker from './index.js';
import { SECURITY_HEADERS } from './headers.js';

const env = { ASSETS: { fetch: async () => new Response('page') } };
const read = (path) => readFileSync(new URL(`../../../${path}`, import.meta.url), 'utf8');
const send = (body, headers = {}, init = {}) =>
  worker.fetch(new Request('https://tenbyo.koeda.me/mcp', {
    method: 'POST', body: typeof body === 'string' ? body : JSON.stringify(body), headers: { 'Content-Type': 'application/json', ...headers }, ...init,
  }), env);
const rpc = async (method, params, headers) => (await send({ jsonrpc: '2.0', id: 1, method, params }, headers)).json();
const call = async (name, args) => (await rpc('tools/call', { name, arguments: args })).result;

test('when a client initializes, it gets the version it asked for and the library version', async () => {
  const { result } = await rpc('initialize', { protocolVersion: '2025-06-18', capabilities: {}, clientInfo: { name: 't', version: '1' } });
  assert.equal(result.protocolVersion, '2025-06-18');
  assert.equal(result.serverInfo.version, read('library.properties').match(/^version=(.+)$/m)[1]);
  assert.equal((await send({ jsonrpc: '2.0', method: 'notifications/initialized' })).status, 202);
});

test('when a client of the 2026-07-28 version calls a tool, the answer is marked complete', async () => {
  const version = '2026-07-28';
  const _meta = { 'io.modelcontextprotocol/protocolVersion': version, 'io.modelcontextprotocol/clientCapabilities': {} };
  const headers = { 'MCP-Protocol-Version': version, 'Mcp-Method': 'tools/call', 'Mcp-Name': 'list_components' };
  const { result } = await rpc('tools/call', { name: 'list_components', arguments: {}, _meta }, headers);
  assert.equal(result.resultType, 'complete');
});

test('when components are listed, all 49 come with code, and a group narrows them', async () => {
  const all = (await call('list_components')).structuredContent.components;
  assert.equal(all.length, 49);
  assert.ok(all.every((c) => c.code && c.description));
  const some = (await call('list_components', { group: all[0].group })).structuredContent.components;
  assert.ok(some.length > 0 && some.length < all.length);
});

test('when any listed file is read, it is the file in the repository', async () => {
  const { result } = await rpc('tools/list');
  const paths = result.tools.find((t) => t.name === 'get_file').inputSchema.properties.path.enum;
  for (const path of paths) assert.equal((await call('get_file', { path })).content[0].text, read(path));
});

test('when a starter is asked for, it has the panel, input and theme that were chosen', async () => {
  const code = async (args) => (await call('get_starter', args)).content[0].text;
  const arduino = await code({ platform: 'arduino', panel: 'sh1106_spi', input: 'encoder', theme: 'quiet' });
  for (const part of ['SH1106_SPI oled', 'keys.encoder(', 'theme::quiet']) assert.ok(arduino.includes(part), part);
  for (const platform of ['esp-idf', 'raspberry-pi']) {
    const native = await code({ platform, panel: 'sh1106_i2c', theme: 'band' });
    assert.ok(native.includes('SH1106_I2C oled') && !native.includes('SSD1306'), platform);
    assert.equal(native.split('setTheme(theme::band);').length, 2, platform);
  }
});

test('when the ESP-IDF setup is described, it requires the same components as the example project', async () => {
  const requires = read('extras/esp-idf/main/CMakeLists.txt').match(/REQUIRES ([\w ]+)\)/)[1];
  const { starter } = await import('./catalog.js');
  const { notes } = starter({ platform: 'esp-idf', panel: 'ssd1306_i2c' });
  assert.ok(notes.join('\n').includes(`REQUIRES ${requires}.`), `get_starter does not say REQUIRES ${requires}`);
  for (const readme of ['README.md', 'README.ja.md']) assert.ok(read(readme).includes(`\`REQUIRES ${requires}\``), `${readme} does not say REQUIRES ${requires}`);
});

test('when a tool gets arguments it cannot use, it says which values it takes', async () => {
  for (const [name, args, part] of [
    ['get_starter', { platform: 'esp-idf', panel: 'ssd1306_spi' }, 'ssd1306_i2c or sh1106_i2c'],
    ['get_starter', { platform: 'raspberry-pi', panel: 'ssd1306_i2c', input: 'encoder' }, 'must be buttons'],
    ['get_starter', { platform: 'arduino' }, '"panel" is required'],
    ['get_file', { path: '../secret' }, 'must be one of'],
    ['get_file', { path: '' }, 'must be one of'],
    ['get_file', [], 'must be an object'],
    ['list_components', { limit: 1 }, 'unknown argument "limit"'],
  ]) {
    const result = await call(name, args);
    assert.ok(result.isError && result.content[0].text.includes(part), `${name} ${JSON.stringify(args)}: ${result.content[0].text}`);
  }
  assert.equal((await rpc('tools/call', { name: 'none' })).error.code, -32602);
});

test('when resources and skills are listed, each can be read', async () => {
  const { resources } = (await rpc('resources/list')).result;
  for (const { uri } of resources) assert.ok((await rpc('resources/read', { uri })).result.contents[0].text, uri);
  assert.equal((await rpc('skills/list')).result.skills[0].uri, 'skill://tenbyo/SKILL.md');
  assert.equal((await rpc('resources/read', { uri: 'skill://none/SKILL.md' })).error.code, -32002);
});

test('when a request is not a JSON-RPC POST from the web, it is refused', async () => {
  const ping = { jsonrpc: '2.0', id: 1, method: 'ping' };
  assert.equal((await send(undefined, {}, { method: 'GET', body: undefined })).status, 405);
  assert.equal((await send('{')).status, 400);
  for (const version of ['2025-06-18', '2025-11-25', '2026-07-28']) assert.equal((await send([ping], { 'MCP-Protocol-Version': version })).status, 400, version);
  assert.equal((await send('x'.repeat(100000))).status, 413);
  assert.equal((await send(ping, { 'Content-Type': 'text/plain' })).status, 415);
  assert.equal((await send(ping, { Origin: 'http://example.com' })).status, 403);
  assert.equal((await send(ping, { Origin: 'https://example.com' })).status, 200);
});

test('when a client of the 2025-03-26 version sends a batch, each request is answered in an array and notifications are not', async () => {
  const ping = (id) => ({ jsonrpc: '2.0', id, method: 'ping' });
  const note = { jsonrpc: '2.0', method: 'notifications/initialized' };
  for (const headers of [{}, { 'MCP-Protocol-Version': '2025-03-26' }]) {
    const response = await send([ping(1), note, { jsonrpc: '2.0', id: 'b', method: 'tools/list' }], headers);
    assert.equal(response.status, 200);
    const answers = await response.json();
    assert.deepEqual(answers.map((a) => a.id), [1, 'b']);
    assert.deepEqual(answers[0].result, {});
    assert.ok(answers[1].result.tools.length > 0);
  }
  const quiet = await send([note, note]);
  assert.equal(quiet.status, 202);
  assert.equal(await quiet.text(), '');
});

test('when a batch has a bad member, only that member fails; and a batch that is empty or too long is refused', async () => {
  const ping = (id) => ({ jsonrpc: '2.0', id, method: 'ping' });
  const mixed = await (await send([ping(1), 5, { jsonrpc: '2.0', id: 3, method: 'initialize', params: { protocolVersion: '2025-03-26' } }, [ping(4)], ping(5)])).json();
  assert.equal(mixed.length, 5);
  assert.deepEqual(mixed[0], { jsonrpc: '2.0', id: 1, result: {} });
  assert.equal(mixed[1].error.code, -32600);
  assert.deepEqual([mixed[2].id, mixed[2].error.code], [3, -32600]);
  assert.equal(mixed[3].error.code, -32600);
  assert.deepEqual(mixed[4], { jsonrpc: '2.0', id: 5, result: {} });
  assert.equal((await send([])).status, 400);
  assert.equal((await send(Array.from({ length: 10 }, (_, i) => ping(i)))).status, 200);
  assert.equal((await send(Array.from({ length: 11 }, (_, i) => ping(i)))).status, 400);
});

test('when a batch is sent, the rate limiter counts the one request, so a batch can cost at most 10 times a single message', async () => {
  const keys = [];
  const counting = { ...env, MCP_RATE_LIMITER: { limit: async ({ key }) => { keys.push(key); return { success: true }; } } };
  const batch = Array.from({ length: 10 }, (_, id) => ({ jsonrpc: '2.0', id, method: 'ping' }));
  const response = await worker.fetch(new Request('https://tenbyo.koeda.me/mcp', { method: 'POST', body: JSON.stringify(batch), headers: { 'Content-Type': 'application/json', 'CF-Connecting-IP': '203.0.113.9' } }), counting);
  assert.equal(response.status, 200);
  assert.deepEqual(keys, ['203.0.113.9']);
});

test('when the address is not /mcp, the static file is served', async () => {
  assert.equal(await (await worker.fetch(new Request('https://tenbyo.koeda.me/'), env)).text(), 'page');
});

const REQUIRED_HEADERS = ['Content-Security-Policy', 'Permissions-Policy', 'Referrer-Policy', 'Strict-Transport-Security', 'X-Content-Type-Options'];
const pageHeaders = () => Object.fromEntries(read('extras/web/static/_headers').split(/\n(?=\S)/)[0].split('\n').slice(1).filter(Boolean).map((l) => l.trim().split(/: (.*)/s).slice(0, 2)));

test('when the security headers are listed, the pages and the endpoint each list exactly the required five, and all but the policy are equal', () => {
  assert.deepEqual(Object.keys(pageHeaders()).sort(), REQUIRED_HEADERS);
  assert.deepEqual(Object.keys(SECURITY_HEADERS).sort(), REQUIRED_HEADERS);
  for (const name of REQUIRED_HEADERS) if (name !== 'Content-Security-Policy') assert.equal(pageHeaders()[name], SECURITY_HEADERS[name], name);
});

test('when the content security policy is read, the pages and the endpoint both refuse framing, a base tag and form posts', () => {
  for (const policy of [pageHeaders()['Content-Security-Policy'], SECURITY_HEADERS['Content-Security-Policy']]) {
    const rules = new Map(policy.split(';').map((d) => d.trim().split(/ (.*)/s)));
    for (const name of ['default-src', 'base-uri', 'form-action', 'frame-ancestors']) assert.equal(rules.get(name), "'none'", `${name} in ${policy}`);
  }
});

test('when the endpoint answers anything, even an error, the response carries every security header and is not cached', async () => {
  const ping = { jsonrpc: '2.0', id: 1, method: 'ping' };
  const failing = { ...env, MCP_RATE_LIMITER: { limit: async () => { throw new Error('limiter down'); } } };
  const refused = { ...env, MCP_RATE_LIMITER: { limit: async () => ({ success: false }) } };
  const quiet = mock.method(console, 'error', () => {});
  const post = (body, headers, withEnv = env) => worker.fetch(new Request('https://tenbyo.koeda.me/mcp', { method: 'POST', body, headers: { 'Content-Type': 'application/json', ...headers } }), withEnv);
  try {
    const responses = {
      200: await send(ping), 202: await send({ jsonrpc: '2.0', method: 'notifications/initialized' }), 204: await send(undefined, {}, { method: 'OPTIONS', body: undefined }),
      400: await send('{'), 403: await send(ping, { Origin: 'http://example.com' }), 405: await send(undefined, {}, { method: 'GET', body: undefined }),
      406: await send(ping, { Accept: 'text/html' }), 413: await send('x'.repeat(65537)), 415: await send(ping, { 'Content-Type': 'text/plain' }),
      429: await post(JSON.stringify(ping), {}, refused), 500: await post(JSON.stringify(ping), {}, failing),
    };
    for (const [status, response] of Object.entries(responses)) {
      assert.equal(response.status, Number(status));
      for (const [name, value] of Object.entries(SECURITY_HEADERS)) assert.equal(response.headers.get(name), value, `${status} ${name}`);
      assert.equal(response.headers.get('Cache-Control'), 'no-store', status);
    }
  } finally {
    quiet.mock.restore();
  }
});

test('when the website lists the MCP tools, the names are the ones the server offers', async () => {
  const { result } = await rpc('tools/list');
  const offered = result.tools.map((t) => t.name);
  for (const language of ['en', 'ja']) {
    const { agents } = JSON.parse(read(`extras/web/text/${language}.json`));
    assert.deepEqual(agents.tools.map(([name]) => name), offered, language);
  }
});

test('when the tools are listed, each has an outputSchema, and each answer has the structuredContent the schema describes', async () => {
  const { result } = await rpc('tools/list');
  for (const tool of result.tools) assert.equal(tool.outputSchema.type, 'object', tool.name);
  const keys = (name) => Object.keys(result.tools.find((t) => t.name === name).outputSchema.properties).sort();
  const file = await call('get_file', { path: 'README.md' });
  assert.deepEqual(Object.keys(file.structuredContent).sort(), keys('get_file'));
  assert.equal(file.structuredContent.text, file.content[0].text);
  const starter = await call('get_starter', { platform: 'arduino', panel: 'ssd1306_i2c' });
  assert.deepEqual(Object.keys(starter.structuredContent).sort(), keys('get_starter'));
  assert.equal(starter.structuredContent.code, starter.content[0].text);
  assert.ok(starter.structuredContent.notes.every((n) => typeof n === 'string'));
  const components = await call('list_components');
  assert.deepEqual(Object.keys(components.structuredContent), Object.keys(result.tools[0].outputSchema.properties));
});

test('when the tools are listed, each description is from 40 to 1000 characters long', async () => {
  const { result } = await rpc('tools/list');
  for (const { name, description } of result.tools) assert.ok(description.length >= 40 && description.length <= 1000, `${name}: ${description.length}`);
});

test('when server.json is read, it names the endpoint and the version of the library', () => {
  const server = JSON.parse(read('server.json'));
  assert.equal(server.name, 'io.github.koedame/Tenbyo');
  assert.equal(server.version, read('library.properties').match(/^version=(.+)$/m)[1]);
  assert.ok(server.description.length <= 100);
  assert.deepEqual(server.remotes, [{ type: 'streamable-http', url: 'https://tenbyo.koeda.me/mcp' }]);
});

test('when one file carries another version or the tag names another, the version check fails and names the file', () => {
  const files = ['library.properties', 'library.json', 'server.json', 'gemini-extension.json', 'src/Tenbyo.h'];
  const version = read('library.properties').match(/^version=(.+)$/m)[1];
  const check = (changed, ...extra) => {
    const root = mkdtempSync(join(tmpdir(), 'tenbyo-version-'));
    for (const file of files) {
      mkdirSync(dirname(join(root, file)), { recursive: true });
      writeFileSync(join(root, file), file === changed ? read(file).replaceAll(version, '9.9.9') : read(file));
    }
    return spawnSync('python3', [fileURLToPath(new URL('../../test/versions.py', import.meta.url)), '--root', root, ...extra], { encoding: 'utf8' });
  };
  assert.equal(check(null).status, 0);
  assert.equal(check(null, '--tag', `v${version}`).status, 0);
  for (const bad of [`v9.9.9`, version, 'v']) assert.equal(check(null, '--tag', bad).status, 1, bad);
  for (const file of files) {
    const result = check(file);
    assert.equal(result.status, 1, file);
    assert.ok(result.stderr.includes(`${file}: 9.9.9`), `${file}: ${result.stderr}`);
  }
});

test('when a client asks for any version it knows, it gets that version back, and for one it does not know, the newest known one', async () => {
  const ask = async (protocolVersion) => (await rpc('initialize', { protocolVersion, capabilities: {}, clientInfo: { name: 't', version: '1' } })).result.protocolVersion;
  for (const version of ['2025-11-25', '2025-06-18', '2025-03-26']) assert.equal(await ask(version), version);
  assert.equal(await ask('2024-11-05'), '2025-11-25');
});

test('when the body is exactly 65536 bytes it is read, and with one byte more it is refused', async () => {
  const ping = JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'ping' });
  assert.equal((await send(ping + ' '.repeat(65536 - ping.length))).status, 200);
  assert.equal((await send(ping + ' '.repeat(65537 - ping.length))).status, 413);
});

test('when the Origin is a page on this machine it is allowed, and when it only looks like one it is refused', async () => {
  const ping = { jsonrpc: '2.0', id: 1, method: 'ping' };
  for (const origin of ['http://localhost:3000', 'http://127.0.0.1:8080', 'http://[::1]:8080', 'https://example.com'])
    assert.equal((await send(ping, { Origin: origin })).status, 200, origin);
  for (const origin of ['http://localhost.example.com', 'http://example.com', 'null', 'https://example.com/path', 'ftp://localhost'])
    assert.equal((await send(ping, { Origin: origin })).status, 403, origin);
});

test('when the client accepts only something else than JSON, it is told so with 406, and when it accepts JSON in any form, it is answered', async () => {
  const ping = { jsonrpc: '2.0', id: 1, method: 'ping' };
  assert.equal((await send(ping, { Accept: 'text/html' })).status, 406);
  for (const accept of ['application/json', 'application/*', '*/*', 'text/event-stream, application/json'])
    assert.equal((await send(ping, { Accept: accept })).status, 200, accept);
});

test('when a list is asked for with a cursor, only a number inside the list is taken', async () => {
  const all = (await rpc('resources/list')).result.resources;
  assert.equal((await rpc('resources/list', { cursor: '1' })).result.resources.length, all.length - 1);
  for (const cursor of ['0', String(all.length), 'x', '-1', '1.5', '1'.repeat(33), 1, null])
    assert.equal((await rpc('resources/list', { cursor })).error?.code, -32602, JSON.stringify(cursor));
});

const conforms = (schema, value, where = 'value') => {
  if (schema.type === 'object') {
    assert.ok(value !== null && typeof value === 'object' && !Array.isArray(value), `${where} is an object`);
    for (const key of schema.required ?? []) assert.ok(Object.hasOwn(value, key), `${where}.${key} is there`);
    for (const [key, item] of Object.entries(value)) {
      assert.ok(schema.properties?.[key], `${where}.${key} is described`);
      conforms(schema.properties[key], item, `${where}.${key}`);
    }
  } else if (schema.type === 'array') {
    assert.ok(Array.isArray(value), `${where} is an array`);
    value.forEach((item, i) => conforms(schema.items, item, `${where}[${i}]`));
  } else assert.equal(typeof value, schema.type, where);
};

test('when a tool answers, the structured content has the shape its outputSchema describes all the way down', async () => {
  const { result } = await rpc('tools/list');
  const schema = (name) => result.tools.find((t) => t.name === name).outputSchema;
  conforms(schema('list_components'), (await call('list_components')).structuredContent);
  conforms(schema('get_file'), (await call('get_file', { path: 'README.md' })).structuredContent);
  for (const platform of ['arduino', 'esp-idf', 'raspberry-pi']) conforms(schema('get_starter'), (await call('get_starter', { platform, panel: 'ssd1306_i2c' })).structuredContent, platform);
  assert.throws(() => conforms(schema('get_starter'), { code: 1, notes: [] }), /code/);
  assert.throws(() => conforms(schema('list_components'), { components: [{ name: 'a' }] }), /group/);
});

test('when a client is over the rate limit, it gets 429 with Retry-After and nothing is run', async () => {
  const seen = [];
  const limited = { ...env, MCP_RATE_LIMITER: { limit: async ({ key }) => (seen.push(key), { success: false }) } };
  const response = await worker.fetch(new Request('https://tenbyo.koeda.me/mcp', {
    method: 'POST', body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'tools/list' }),
    headers: { 'Content-Type': 'application/json', 'CF-Connecting-IP': '203.0.113.7' },
  }), limited);
  assert.equal(response.status, 429);
  assert.equal(response.headers.get('Retry-After'), '60');
  assert.deepEqual(seen, ['203.0.113.7']);
});

test('when a client is under the rate limit, the call is answered as usual', async () => {
  const open = { ...env, MCP_RATE_LIMITER: { limit: async () => ({ success: true }) } };
  const response = await worker.fetch(new Request('https://tenbyo.koeda.me/mcp', {
    method: 'POST', body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'tools/list' }), headers: { 'Content-Type': 'application/json' },
  }), open);
  assert.equal(response.status, 200);
});

test('when a preflight request arrives, it is not counted against the rate limit', async () => {
  const limited = { ...env, MCP_RATE_LIMITER: { limit: async () => ({ success: false }) } };
  const response = await worker.fetch(new Request('https://tenbyo.koeda.me/mcp', { method: 'OPTIONS' }), limited);
  assert.equal(response.status, 204);
});
