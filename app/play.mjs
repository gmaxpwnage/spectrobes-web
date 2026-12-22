// Runs the recovered scenes: 60 frames a second, the pen on the lower screen, and the keys.
import createGame from './game.mjs?VERSION';

const $ = id => document.getElementById(id);
const say = text => { $('status').textContent = text; };
const collections = {
  full: [[0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF], 127],
  some: [[0x5A6C33A5, 0x96A5C35A, 0xA53C695A], 0b0101001],
  none: [[0, 0, 0], 0],
};
const frameTime = 1000 / 59.8261;
const canvas = $('screens');
const gap = 6, scale = 2;
const places = { logos: 1, book: 2, title: 3, field: 4, backup: 5, planets: 6 };
const buttons = { x: 1, z: 2, shift: 4, enter: 8, arrowright: 16, arrowleft: 32, arrowup: 64, arrowdown: 128, w: 256, q: 512, s: 1024, a: 2048 };
const input = { events: [], x: 0, y: 0, touching: false, keys: 0, fresh: 0 };
let game, running = false, due = 0;

const problem = () => game.UTF8ToString(game._gameProblem());
function check(result) {
  if (result < 0) {
    running = false;
    say(problem());
  }
  return result;
}

function openBook(place = [0, 0, 0, 0]) {
  const [seen, owned] = collections[$('collection').value];
  input.events.length = 0, input.touching = false;
  running = check(game._gameOpenBook(...seen, owned, ...place)) > 0;
  due = performance.now();
}

function frame() {
  // One change of the pen for each frame, so that a quick tap is not lost.
  const event = input.events.shift();
  if (event) input.x = event.x, input.y = event.y;
  if (event) input.touching = event.type !== 'up';
  const result = check(game._gameFrame(+(event?.type === 'down'), +(event?.type === 'up'), +input.touching, input.x, input.y,
                                       input.keys | input.fresh, input.fresh));
  input.fresh = 0;
  if (changes !== game._gameChipChanges()) changes = game._gameChipChanges(), keepSave();
  if (result === 0) sceneOver();
}

// The save chip lives in the storage of the browser. Writing a file takes many frames, so wait until it is quiet.
const saveName = 'spectrobes save';
let changes = 0, keeping = 0;
function chip() {
  const at = game._gameChip();
  return game.HEAPU8.subarray(at, at + 0x10000);
}
function storeSave() {
  clearTimeout(keeping), keeping = 0;
  let text = '';
  for (const byte of chip()) text += String.fromCharCode(byte);
  try { localStorage.setItem(saveName, btoa(text)); } catch { say('This browser does not let the page keep your saved game.'); }
}
function keepSave() {
  clearTimeout(keeping);
  keeping = setTimeout(storeSave, 300);
}
addEventListener('pagehide', () => { if (keeping) storeSave(); });
function insertSave() {
  try {
    const text = atob(localStorage.getItem(saveName) ?? '');
    if (text.length === 0x10000) chip().set(Uint8Array.from(text, letter => letter.charCodeAt(0)));
  } catch { /* an empty chip then */ }
}

function openTitle() {
  input.events.length = 0, input.touching = false;
  running = check(game._gameOpenTitle(0)) > 0;
  due = performance.now();
}

function openField() {
  input.events.length = 0, input.touching = false;
  running = check(game._gameOpenField()) > 0;
  due = performance.now();
  if (running) say('The field: walk with the arrow keys.');
}

function turnOn() {
  input.events.length = 0, input.touching = false;
  running = check(game._gameTurnOn()) > 0;
  due = performance.now();
  if (running) say('The logos of a console that was just turned on.');
}

const begun = {
  title: 'The title: touch the lower screen, or use the arrow keys and X.',
  field: 'The field: walk with the arrow keys, X to talk and look.',
  backup: 'Saving. Keep the page open.',
  planets: 'The planets: touch one, then its name to look closer. The conversations here are not connected yet.',
};
// Where the player went from the field, in the numbers of map::Target
const parts = {3: 'The excavation', 4: 'The lab', 6: 'The phone', 13: 'The movie', 14: 'The battle', 23: 'The battle'};

function sceneOver() {
  const from = game._gamePlace();
  if (from !== places.book) {
    const left = game._gameLeft();
    input.events.length = 0, input.touching = false;
    const connected = check(game._gameNext());
    due = performance.now();
    if (connected < 0) return;
    if (connected === 0) {
      // Back into the room, as after a scene that changed nothing
      if (from === places.field) running = check(game._gameSkip()) > 0;
      else return openTitle(), running && say('That part is not connected yet. Back to the title.');
      return running && say(`${parts[left] ?? 'That part'} is not connected yet, so you are back in the room.`);
    }
    running = true;
    const place = Object.keys(places).find(name => places[name] === game._gamePlace());
    return say(begun[place] ?? '');
  }
  const at = game._malloc(20);
  game._gameBook(at);
  const [step, page, entry, names, list] = game.HEAP32.subarray(at / 4, at / 4 + 5);
  game._free(at);
  const opened = step === 2;
  openBook(opened ? [page, entry, names, list] : undefined);
  say(opened ? `You opened ${page ? 'special form' : 'family'} ${entry + 1}. Its 3D viewer is not connected yet, so the book opens again.`
             : 'You left the picture book. The next scene is not connected yet, so it opens again.');
}

const draw = () => check(game._gameDraw(scale));

function tick(now) {
  requestAnimationFrame(tick);
  if (!running) return;
  if (now - due > 250) due = now - frameTime;  // after a pause, do not catch up
  let changed = false;
  while (running && now - due >= frameTime) frame(), due += frameTime, changed = true;
  if (changed) draw();
}

function load(bytes) {
  const at = game._malloc(bytes.length);
  game.HEAPU8.set(bytes, at);
  const result = check(game._gameLoad(at, bytes.length));
  game._free(at);
  if (result < 0) return;
  insertSave(), changes = 0;
  turnOn();
}

const point = e => {
  const box = canvas.getBoundingClientRect();
  const x = (e.clientX - box.left) / box.width * 256, y = (e.clientY - box.top) / box.height * (384 + gap) - 192 - gap;
  return { x: Math.max(0, Math.min(255, Math.floor(x))), y: Math.max(0, Math.min(191, Math.floor(y))), outside: y < 0 };
};
let pen = null;
canvas.addEventListener('pointerdown', e => {
  if (pen !== null || point(e).outside) return;
  pen = e.pointerId;
  canvas.setPointerCapture(pen);
  input.events.push({ type: 'down', ...point(e) });
});
canvas.addEventListener('pointermove', e => {
  if (e.pointerId !== pen) return;
  const last = input.events.at(-1);
  if (last?.type === 'move') Object.assign(last, point(e));
  else input.events.push({ type: 'move', ...point(e) });
});
for (const type of ['pointerup', 'pointercancel']) canvas.addEventListener(type, e => {
  if (e.pointerId !== pen) return;
  pen = null;
  input.events.push({ type: 'up', ...point(e) });
});
$('book').addEventListener('click', () => {
  if (!game) return;
  openBook();
  if (running) say('Drag a number to the box at the top to open it. The tab with the second symbol has the special forms.');
});
$('power').addEventListener('click', turnOn);
$('back').addEventListener('click', () => { input.fresh |= buttons.z; });
addEventListener('keydown', e => {
  const button = buttons[e.key.toLowerCase()];
  if (!button || e.ctrlKey || e.metaKey || e.altKey || e.target.matches('button, input, select')) return;
  e.preventDefault();
  if (!e.repeat) input.keys |= button, input.fresh |= button;
});
addEventListener('keyup', e => { input.keys &= ~(buttons[e.key.toLowerCase()] ?? 0); });
addEventListener('blur', () => { input.keys = 0; });
$('collection').addEventListener('change', () => { if (running) openBook(); });
$('rom').addEventListener('change', async e => {
  const file = e.target.files[0];
  if (file) load(new Uint8Array(await file.arrayBuffer()));
});

try {
  game = await createGame({ locateFile: file => `./${file}?VERSION` });
  // For tests, in a build with PICTURE_TEST.
  if (new URLSearchParams(location.search).has('check')) window.game = game;
  else requestAnimationFrame(tick);
  // When the checkout itself is served on this computer, its cartridge file is used at once.
  if (['localhost', '127.0.0.1'].includes(location.hostname)) {
    const answer = await fetch('/Spectrobes.nds').catch(() => null);
    if (answer?.ok) load(new Uint8Array(await answer.arrayBuffer()));
  }
} catch (error) {
  say(`The game could not start: ${error.message}`);
}
