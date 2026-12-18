// Resolve a path inside /public against Vite's base URL (works at domain root or a sub-path).
export function asset(path = '') {
  const base = import.meta.env.BASE_URL || './';
  return `${base.replace(/\/?$/, '/')}${String(path).replace(/^\/+/, '')}`;
}
