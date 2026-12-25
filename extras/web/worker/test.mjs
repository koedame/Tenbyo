// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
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

test('when components are listed, all 30 come with code, and a group narrows them', async () => {
  const all = (await call('list_components')).structuredContent.components;
  assert.equal(all.length, 30);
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
  assert.equal((await send([ping])).status, 400);
  assert.equal((await send('x'.repeat(100000))).status, 413);
  assert.equal((await send(ping, { 'Content-Type': 'text/plain' })).status, 415);
  assert.equal((await send(ping, { Origin: 'http://example.com' })).status, 403);
  assert.equal((await send(ping, { Origin: 'https://example.com' })).status, 200);
});

test('when the address is not /mcp, the static file is served', async () => {
  assert.equal(await (await worker.fetch(new Request('https://tenbyo.koeda.me/'), env)).text(), 'page');
});

test('the endpoint sends the same security headers as the pages', () => {
  const pages = Object.fromEntries(read('extras/web/static/_headers').split(/\n(?=\S)/)[0].split('\n').slice(1).filter(Boolean).map((l) => l.trim().split(/: (.*)/s).slice(0, 2)));
  for (const [name, value] of Object.entries(SECURITY_HEADERS)) if (name !== 'Content-Security-Policy') assert.equal(pages[name], value, name);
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

test('when server.json is read, it names the endpoint and the version of the library', () => {
  const server = JSON.parse(read('server.json'));
  assert.equal(server.name, 'io.github.koedame/Tenbyo');
  assert.equal(server.version, read('library.properties').match(/^version=(.+)$/m)[1]);
  assert.ok(server.description.length <= 100);
  assert.deepEqual(server.remotes, [{ type: 'streamable-http', url: 'https://tenbyo.koeda.me/mcp' }]);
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
