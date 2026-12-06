// Builds the native Dreamports SDL3 launcher binary (launcher/main.c + loader.c + host/sdl3.c).
import { join } from 'node:path';
import { buildLauncher } from '../tools/lib/c.mjs';
import { LOCAL } from '../tools/lib/paths.mjs';

const defaultOut = join(LOCAL, 'launcher', process.platform === 'win32' ? 'dreamports-launcher.exe' : 'dreamports-launcher');
const out = process.argv[2] || defaultOut;
console.log(buildLauncher(out));
