// SPDX-License-Identifier: MIT
import { CORS_HEADERS, CORS_PREFLIGHT_HEADERS, SECURITY_HEADERS, withHeaders } from './headers.js';
import { errorBody, handleBatch, handleMessage, invalidRequest, parseError, RpcError } from './protocol.js';

const ENDPOINT = '/mcp';
const MAX_BODY_BYTES = 65536;
const RETRY_AFTER_SECONDS = 60;
const LOCAL_HOSTS = new Set(['localhost', '127.0.0.1', '[::1]']);

export function checkOrigin(value) {
  if (value === null) return true;
  let url;
  try {
    url = new URL(value);
  } catch {
    return false;
  }
  if (url.origin !== value) return false;
  if (url.protocol === 'https:') return true;
  return url.protocol === 'http:' && LOCAL_HOSTS.has(url.hostname);
}

const json = (status, body, extra = {}) =>
  new Response(body === null ? null : JSON.stringify(body), {
    status,
    headers: body === null ? { ...CORS_HEADERS, ...extra } : { 'Content-Type': 'application/json', ...CORS_HEADERS, ...extra },
  });

const httpError = (status, message, extra) => json(status, errorBody(undefined, invalidRequest(message)), extra);

class TooLarge extends Error {}

async function readBody(request, limit) {
  const declared = request.headers.get('Content-Length');
  if (declared !== null && Number(declared) > limit) throw new TooLarge();
  if (!request.body) return '';
  const reader = request.body.getReader();
  const chunks = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.byteLength;
    if (total > limit) {
      await reader.cancel();
      throw new TooLarge();
    }
    chunks.push(value);
  }
  const bytes = new Uint8Array(total);
  let at = 0;
  for (const chunk of chunks) {
    bytes.set(chunk, at);
    at += chunk.byteLength;
  }
  return new TextDecoder('utf-8', { fatal: true }).decode(bytes);
}

const mediaType = (value) => (value ?? '').split(';')[0].trim().toLowerCase();

function acceptsJson(accept) {
  if (accept === null || accept.trim() === '') return true;
  return accept.split(',').some((part) => ['application/json', 'application/*', '*/*'].includes(mediaType(part)));
}

async function handleEndpoint(request, env) {
  if (!checkOrigin(request.headers.get('Origin'))) return httpError(403, 'Origin not allowed');
  if (request.method === 'OPTIONS') return new Response(null, { status: 204, headers: CORS_PREFLIGHT_HEADERS });
  if (request.method !== 'POST') return httpError(405, 'Use POST; this endpoint has no event stream and no sessions', { Allow: 'POST, OPTIONS' });

  if (env.MCP_RATE_LIMITER) {
    const { success } = await env.MCP_RATE_LIMITER.limit({ key: request.headers.get('CF-Connecting-IP') ?? 'unknown' });
    if (!success) return httpError(429, 'Too many requests; try again shortly', { 'Retry-After': String(RETRY_AFTER_SECONDS) });
  }

  if (mediaType(request.headers.get('Content-Type')) !== 'application/json') return httpError(415, 'Content-Type must be application/json');
  if (!acceptsJson(request.headers.get('Accept'))) return httpError(406, 'This endpoint answers with application/json');

  let text;
  try {
    text = await readBody(request, MAX_BODY_BYTES);
  } catch (error) {
    if (error instanceof TooLarge) return httpError(413, 'Request body is too large');
    return json(400, errorBody(undefined, parseError('Request body is not valid UTF-8')));
  }

  let message;
  try {
    message = JSON.parse(text);
  } catch {
    return json(400, errorBody(undefined, parseError('Request body is not valid JSON')));
  }

  try {
    const { status, body } = await (Array.isArray(message) ? handleBatch : handleMessage)(message, request.headers);
    return json(status, body);
  } catch (error) {
    if (error instanceof RpcError) return json(error.status, errorBody(undefined, error));
    throw error;
  }
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname !== ENDPOINT) return env.ASSETS.fetch(request);
    let response;
    try {
      response = await handleEndpoint(request, env);
    } catch (error) {
      console.error(JSON.stringify({ message: 'mcp endpoint failed', error: String(error?.stack ?? error) }));
      response = json(500, errorBody(undefined, new RpcError(-32603, 'Internal error')));
    }
    return withHeaders(response, SECURITY_HEADERS, { 'Cache-Control': 'no-store' });
  },
};
