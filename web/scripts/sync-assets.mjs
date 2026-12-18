// Copies optimised screenshots into web/public and generates downloads/release.json
// from the staged GitHub release artifacts in ../releases.
//
// The Android APK/AAB are distributed from GitHub Releases (not bundled into the
// static site): https://github.com/hdlopesrocha/amazing-vr/releases
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const webRoot = path.resolve(here, '..');
const repoRoot = path.resolve(webRoot, '..');
const publicDir = path.join(webRoot, 'public');

const GITHUB_REPO = process.env.GITHUB_REPO || 'hdlopesrocha/amazing-vr';
const GITHUB_PAGES_URL = process.env.GITHUB_PAGES_URL || 'https://hdlopesrocha.github.io/amazing-vr/';

const screensDir = path.join(publicDir, 'media', 'screens');
const outputsDir = path.join(publicDir, 'media', 'outputs');
const downloadsDir = path.join(publicDir, 'downloads');

for (const dir of [screensDir, outputsDir, downloadsDir]) {
  fs.rmSync(dir, { recursive: true, force: true });
  fs.mkdirSync(dir, { recursive: true });
}

// ---- 1. Web-optimised effect screenshots (17 × 1920×864 WebP)
// Regenerate with: python3 scripts/optimize_web_images.py
const webShots = path.join(repoRoot, 'docs', 'screenshots', 'web');
const webScreens = path.join(webShots, 'screens');
const webOutputs = path.join(webShots, 'outputs');
if (!fs.existsSync(webScreens)) {
  throw new Error(`Missing optimised screenshots in ${webScreens}. Run: python3 scripts/optimize_web_images.py`);
}
let screenCount = 0;
for (const file of fs.readdirSync(webScreens).filter((f) => f.endsWith('.webp')).sort()) {
  fs.copyFileSync(path.join(webScreens, file), path.join(screensDir, file));
  screenCount++;
}

// ---- 2. Output-mode and UI captures (WebP)
let outputCount = 0;
for (const file of fs.readdirSync(webOutputs).filter((f) => f.endsWith('.webp')).sort()) {
  fs.copyFileSync(path.join(webOutputs, file), path.join(outputsDir, file));
  outputCount++;
}

// ---- 3. Release metadata from app/build.gradle + releases/
const gradle = fs.readFileSync(path.join(repoRoot, 'app', 'build.gradle'), 'utf8');
const version = gradle.match(/versionName\s+'([^']+)'/)?.[1];
const versionCode = Number(gradle.match(/versionCode\s+(\d+)/)?.[1] ?? 0);
const minSdk = Number(gradle.match(/minSdk\s+(\d+)/)?.[1] ?? 0);
const targetSdk = Number(gradle.match(/targetSdk\s+(\d+)/)?.[1] ?? 0);
if (!version) throw new Error('Could not read versionName from app/build.gradle');
const tag = `v${version}`;

const releasesDir = path.join(repoRoot, 'releases');
const sumsPath = path.join(releasesDir, 'SHA256SUMS');
const notesPath = path.join(releasesDir, 'RELEASE_NOTES.md');
const sums = {};
for (const line of fs.readFileSync(sumsPath, 'utf8').split('\n')) {
  const m = line.trim().match(/^([a-f0-9]{64})\s+(.+)$/);
  if (m) sums[m[2].trim()] = m[1];
}
const notes = fs.readFileSync(notesPath, 'utf8');
const certSha256 = notes.match(/certificate SHA-256:\*\*\s*`([a-f0-9]{64})`/i)?.[1] ?? '';

const apkFile = `amazing-v${version}.apk`;
const apkLatestFile = 'amazing-latest.apk';
const aabFile = `amazing-v${version}.aab`;
const apkPath = path.join(releasesDir, apkFile);
const apkLatestPath = path.join(releasesDir, apkLatestFile);
const aabPath = path.join(releasesDir, aabFile);
for (const f of [apkPath, apkLatestPath, aabPath]) {
  if (!fs.existsSync(f)) {
    throw new Error(`Missing release artifact ${f}. Run scripts/publish_release.sh and commit releases/ first.`);
  }
}

function sha256File(file) {
  return crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex');
}
function mbLabel(bytes) {
  return `${(bytes / (1024 * 1024)).toFixed(2)} MB`;
}
function kbLabel(bytes) {
  return `${Math.round(bytes / 1024)} KB`;
}

const apkSha = sha256File(apkPath);
const latestSha = sha256File(apkLatestPath);
const aabSha = sha256File(aabPath);
if (apkSha !== sums[apkFile]) {
  throw new Error(`SHA256SUMS mismatch for ${apkFile}: got ${apkSha}, expected ${sums[apkFile]}`);
}
if (latestSha !== sums[apkLatestFile]) {
  throw new Error(`SHA256SUMS mismatch for ${apkLatestFile}: got ${latestSha}, expected ${sums[apkLatestFile]}`);
}
if (latestSha !== apkSha) {
  throw new Error(`${apkLatestFile} must be byte-identical to ${apkFile}`);
}
if (aabSha !== sums[aabFile]) {
  throw new Error(`SHA256SUMS mismatch for ${aabFile}: got ${aabSha}, expected ${sums[aabFile]}`);
}

const downloadBase = `https://github.com/${GITHUB_REPO}/releases/download/${tag}`;
const latestBase = `https://github.com/${GITHUB_REPO}/releases/latest/download`;
const apkSize = fs.statSync(apkPath).size;
const aabSize = fs.statSync(aabPath).size;

const release = {
  name: 'Microdose Vulkan Lab',
  version,
  versionCode,
  tag,
  package: 'com.amazingvr.microdose',
  minSdk,
  targetSdk,
  abis: ['arm64-v8a', 'x86_64'],
  certSha256,
  repo: GITHUB_REPO,
  pagesUrl: GITHUB_PAGES_URL,
  releaseUrl: `https://github.com/${GITHUB_REPO}/releases/tag/${tag}`,
  latestReleaseUrl: `https://github.com/${GITHUB_REPO}/releases/latest`,
  apk: {
    file: apkFile,
    latestFile: apkLatestFile,
    size: apkSize,
    sizeLabel: mbLabel(apkSize),
    kbLabel: kbLabel(apkSize),
    sha256: apkSha,
    url: `${downloadBase}/${apkFile}`,
    latestUrl: `${latestBase}/${apkLatestFile}`,
  },
  aab: {
    file: aabFile,
    size: aabSize,
    sizeLabel: mbLabel(aabSize),
    sha256: aabSha,
    url: `${downloadBase}/${aabFile}`,
  },
  checksumsFile: 'SHA256SUMS',
  checksumsUrl: `${downloadBase}/SHA256SUMS`,
  notesFile: 'RELEASE_NOTES.md',
  notesUrl: `${downloadBase}/RELEASE_NOTES.md`,
  apkModified: fs.statSync(apkPath).mtime.toISOString().slice(0, 10),
};
fs.writeFileSync(path.join(downloadsDir, 'release.json'), JSON.stringify(release, null, 2) + '\n', 'utf8');

console.log(`Synced ${screenCount} optimised effect screenshots, ${outputCount} output/UI captures`);
console.log(`Linked release ${tag} (${release.apk.kbLabel} APK, ${release.aab.sizeLabel} AAB) from github.com/${GITHUB_REPO}`);
console.log(`  latest alias : ${release.apk.latestUrl}`);
console.log(`  versioned APK: ${release.apk.url}`);
console.log(`  APK sha256   : ${apkSha}`);
