// SPDX-License-Identifier: MIT
import data from './data.json' with { type: 'json' };
import { INPUTS, PANELS, THEMES, sketch } from '../sketch.js';

export const VERSION = data.version;
const FILES = new Map(data.files.map((f) => [f.path, f]));
const INPUT_NAMES = ['buttons', 'encoder', 'one_button'];
const NATIVE = {
  'esp-idf': {
    path: 'extras/esp-idf/main/main.cpp',
    before: '\n  int64_t last',
    notes: [
      'Needs ESP-IDF 5.3 or later. Clone https://github.com/koedame/Tenbyo as components/Tenbyo in the project and save the code as main/main.cpp.',
      'Build with: idf.py set-target <chip>, then idf.py build.',
    ],
  },
  'raspberry-pi': {
    path: 'extras/raspberry-pi/main.cpp',
    before: '\n  Canvas c;',
    notes: [
      'For Raspberry Pi with Linux. A Raspberry Pi Pico uses the platform "arduino". Turn on I2C with: sudo raspi-config nonint do_i2c 0',
      'Clone https://github.com/koedame/Tenbyo, save the code as main.cpp in it, and build there with: g++ -std=c++17 -O2 -Isrc src/*.cpp main.cpp -o app',
    ],
  },
};
const COMMON = [
  'Change the pin numbers to match the wiring. Each button goes between its pin and GND, with no resistor.',
  'Tenbyo has been tried on real hardware only on a plain ESP32 with a 128x64 SSD1306 on I2C (Arduino core). SH1106, SPI, 3- and 4-button input, the rotary encoder, ESP-IDF, Raspberry Pi and other boards are not tried. Tell the user if their setup differs.',
];

export class NotFound extends Error {}
class ToolInputError extends Error {}

export const RESOURCES = data.files.map((f) => ({
  uri: f.uri,
  name: f.path === data.skill.path ? data.skill.frontmatter.name : f.path,
  description: f.description,
  mimeType: f.mimeType,
  size: f.size,
}));
const BY_URI = new Map(data.files.map((f) => [f.uri, f]));
const SKILL = FILES.get(data.skill.path);
export const SKILLS = [
  { uri: SKILL.uri, frontmatter: data.skill.frontmatter, resources: [{ uri: SKILL.uri, digest: `sha256:${SKILL.sha256}`, size: SKILL.size }] },
];

export function readResource(uri) {
  const file = BY_URI.get(uri);
  if (!file) throw new NotFound(`Resource not found: ${uri}`);
  return { uri, mimeType: file.mimeType, text: file.text };
}

const ANNOTATIONS = { readOnlyHint: true, destructiveHint: false, idempotentHint: true, openWorldHint: false };
const GROUPS = [...new Set(data.components.map((c) => c.group))];

export const TOOLS = [
  {
    name: 'list_components',
    title: 'List the components',
    description: 'Lists the screen components of Tenbyo with what each is for and the code that draws it.',
    inputSchema: {
      type: 'object',
      properties: { group: { type: 'string', enum: GROUPS, description: 'Only the components of this group. Leave it out for all of them.' } },
      additionalProperties: false,
    },
    outputSchema: {
      type: 'object',
      properties: {
        components: {
          type: 'array',
          items: {
            type: 'object',
            properties: { name: { type: 'string' }, group: { type: 'string' }, description: { type: 'string' }, code: { type: 'string' } },
            required: ['name', 'group', 'description', 'code'],
          },
        },
      },
      required: ['components'],
    },
    annotations: ANNOTATIONS,
  },
  {
    name: 'get_file',
    title: 'Read a file of the library',
    description:
      'Returns one file of the Tenbyo repository. The headers in src/ are the API reference. The files are:\n' +
      data.files.map((f) => `- ${f.path}: ${f.description}`).join('\n'),
    inputSchema: {
      type: 'object',
      properties: { path: { type: 'string', enum: data.files.map((f) => f.path), description: 'The path in the repository.' } },
      required: ['path'],
      additionalProperties: false,
    },
    outputSchema: {
      type: 'object',
      properties: {
        path: { type: 'string', description: 'The path that was asked for.' },
        mimeType: { type: 'string' },
        text: { type: 'string', description: 'The whole file.' },
      },
      required: ['path', 'mimeType', 'text'],
    },
    annotations: ANNOTATIONS,
  },
  {
    name: 'get_starter',
    title: 'Get a starter program',
    description:
      'Returns a complete first program, a settings list with two switches, for a platform, panel and input. ' +
      'The platforms esp-idf and raspberry-pi take I2C panels and buttons only.',
    inputSchema: {
      type: 'object',
      properties: {
        platform: {
          type: 'string',
          enum: ['arduino', ...Object.keys(NATIVE)],
          description: 'arduino is any board on the Arduino core, such as ESP32, ESP8266 and Raspberry Pi Pico. raspberry-pi is a Raspberry Pi with Linux.',
        },
        panel: {
          type: 'string',
          enum: PANELS.map((p) => p.id),
          description: 'The controller and its connection. 0.96 inch panels usually have an SSD1306, 1.3 inch panels an SH1106. u8g2 and adafruit draw through those libraries.',
        },
        input: { type: 'string', enum: INPUT_NAMES, description: 'buttons is up, down and OK. Defaults to buttons.' },
        theme: { type: 'string', enum: THEMES, description: 'link is the default, band is the boldest, quiet suits a panel that is always on.' },
      },
      required: ['platform', 'panel'],
      additionalProperties: false,
    },
    outputSchema: {
      type: 'object',
      properties: {
        code: { type: 'string', description: 'The complete program.' },
        notes: { type: 'array', items: { type: 'string' }, description: 'What to do with the code: install, build, wiring.' },
      },
      required: ['code', 'notes'],
    },
    annotations: ANNOTATIONS,
  },
];

function validate(schema, args = {}) {
  if (typeof args !== 'object' || args === null || Array.isArray(args)) throw new ToolInputError('arguments must be an object');
  for (const key of Object.keys(args)) if (!Object.hasOwn(schema.properties, key)) throw new ToolInputError(`unknown argument "${key}"`);
  for (const key of schema.required ?? []) if (!Object.hasOwn(args, key)) throw new ToolInputError(`"${key}" is required`);
  for (const [key, value] of Object.entries(args)) {
    const allowed = schema.properties[key].enum;
    if (!allowed.includes(value)) throw new ToolInputError(`"${key}" must be one of: ${allowed.join(', ')}`);
  }
  return args;
}

export function starter({ platform, panel, input = 'buttons', theme = 'link' }) {
  const chosen = PANELS.find((p) => p.id === panel);
  if (platform === 'arduino') {
    const notes = ['Install https://github.com/koedame/Tenbyo as an Arduino library and save the code as a sketch.', ...COMMON];
    return { code: sketch(chosen, INPUTS[INPUT_NAMES.indexOf(input)], theme), notes };
  }
  if (chosen.kind !== 'i2c') throw new ToolInputError(`on ${platform}, "panel" must be ssd1306_i2c or sh1106_i2c`);
  if (input !== 'buttons') throw new ToolInputError(`on ${platform}, "input" must be buttons`);
  const { path, before, notes } = NATIVE[platform];
  const code = FILES.get(path).text
    .replace('SSD1306_I2C', chosen.object.split(' ')[0])
    .replace(before, `\n  setTheme(theme::${theme});${before}`);
  return { code, notes: [...notes, ...COMMON] };
}

const text = (value) => ({ type: 'text', text: value });

export function callTool(name, rawArgs) {
  const tool = TOOLS.find((t) => t.name === name);
  if (!tool) return null;
  try {
    const args = validate(tool.inputSchema, rawArgs);
    if (name === 'get_file') {
      const { path, mimeType, text: body } = FILES.get(args.path);
      return { content: [text(body)], structuredContent: { path, mimeType, text: body } };
    }
    if (name === 'get_starter') {
      const { code, notes } = starter(args);
      return { content: [text(code), text(notes.map((n) => `- ${n}`).join('\n'))], structuredContent: { code, notes } };
    }
    const components = data.components.filter((c) => !args.group || c.group === args.group);
    return {
      content: [text(components.map((c) => `${c.name} (${c.group}): ${c.description}\n${c.code}`).join('\n\n'))],
      structuredContent: { components },
    };
  } catch (error) {
    if (error instanceof ToolInputError) return { content: [text(`Invalid arguments for ${name}: ${error.message}.`)], isError: true };
    throw error;
  }
}
