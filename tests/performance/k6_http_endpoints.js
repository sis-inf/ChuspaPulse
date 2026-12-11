// Prueba de carga k6 de los endpoints HTTP de ChuspaPulse.
// Uso: k6 run -e BASE_URL=http://127.0.0.1:8080 tests/performance/k6_http_endpoints.js
import http from 'k6/http';
import { check, group, sleep } from 'k6';

const BASE_URL = __ENV.BASE_URL || 'http://127.0.0.1:8080';

export const options = {
  stages: [
    { duration: '10s', target: 10 },
    { duration: '30s', target: 10 },
    { duration: '10s', target: 0 },
  ],
  thresholds: {
    'http_req_duration{endpoint:health}': ['p(95)<50'],
    'http_req_duration{endpoint:prometheus}': ['p(95)<50'],
    http_req_failed: ['rate<0.01'],
    checks: ['rate>0.99'],
  },
};

function jsonCumple(res, validar) {
  try {
    return validar(res.json());
  } catch (e) {
    return false;
  }
}

function probar(ruta, endpoint, formatoValido) {
  group(ruta, () => {
    const res = http.get(`${BASE_URL}${ruta}`, { tags: { endpoint } });
    check(res, {
      [`${ruta} responde 200`]: (r) => r.status === 200,
      [`${ruta} tiene el formato esperado`]: formatoValido,
    });
  });
}

export default function () {
  probar('/health', 'health', (r) => jsonCumple(r, (b) => b.status === 'ok'));
  probar('/ready', 'ready', (r) => jsonCumple(r, (b) => b.status === 'ready'));
  probar('/metrics/prometheus', 'prometheus', (r) =>
    String(r.headers['Content-Type']).startsWith('text/plain') &&
    String(r.body).includes('# TYPE chuspapulse_'));
  probar('/metrics/history', 'history', (r) =>
    jsonCumple(r, (b) => Array.isArray(b.snapshots)));
  probar('/alerts', 'alerts', (r) =>
    jsonCumple(r, (b) => Array.isArray(b.alerts)));
  sleep(1);
}
