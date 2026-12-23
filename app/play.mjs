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
const gap = 90;  // as far apart as on the console, see the hinge in index.html
let scale = 2;
const places = { logos: 1, book: 2, title: 3, field: 4, backup: 5, planets: 6, excavation: 7, lab: 8, awakening: 9, team: 10, battle: 11, result: 12, briefing: 13, chambers: 14, chamber: 15, minerals: 16, moving: 17, evolution: 18, parts: 19, lights: 20,
                 mobile: 21, status: 22, items: 23, gear: 24, squad: 25, stock: 26, rename: 27, viewer: 28, cubes: 29, card: 30, shop: 31, ultimate: 32, course: 33, puzzle: 34, slides: 35, credits: 36, movie: 37 };
const buttons = { x: 1, z: 2, shift: 4, enter: 8, arrowright: 16, arrowleft: 32, arrowup: 64, arrowdown: 128, w: 256, q: 512, s: 1024, a: 2048,
                  b: 4096 };  // no button: blows into the microphone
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

// The sound: the page asks for as many samples as each frame of the game has, and a worklet plays them.
const player = `registerProcessor('player', class extends AudioWorkletProcessor {
  constructor() {
    super();
    this.ring = new Float32Array(32768), this.from = 0, this.to = 0, this.ready = false;
    this.port.onmessage = ({ data }) => {
      for (const v of data) this.ring[this.to++ & 32767] = v;
      if (this.to - this.from > 16384) this.from = this.to - 8192;  // too late already
    };
  }
  process(_, [[left, right]]) {
    const waits = this.to - this.from;
    if (!this.ready && waits < 4800) return true;  // 50 ms ahead, against gaps
    this.ready = waits >= 2 * left.length;
    if (this.ready) for (let i = 0; i < left.length; ++i) left[i] = this.ring[this.from++ & 32767], right[i] = this.ring[this.from++ & 32767];
    return true;
  }
})`;
let audio, speaker, gain;
async function startSound() {
  if (audio) return void audio.resume();
  try {
    audio = new AudioContext({ sampleRate: 48000 });
    await audio.audioWorklet.addModule(URL.createObjectURL(new Blob([player], { type: 'text/javascript' })));
    gain = new GainNode(audio, { gain: loudness() });
    const node = new AudioWorkletNode(audio, 'player', { numberOfInputs: 0, outputChannelCount: [2] });
    node.connect(gain).connect(audio.destination), speaker = node.port;
  } catch { /* silent then */ }
}
const loudness = () => ($('volume').value / 100) ** 2;
for (const type of ['pointerup', 'keydown']) addEventListener(type, startSound);  // Browsers wait for the player here.
$('volume').addEventListener('input', () => {
  if (gain) gain.gain.value = loudness();
  try { localStorage.setItem('spectrobes volume', $('volume').value); } catch { /* only for this visit then */ }
});
try { $('volume').value = localStorage.getItem('spectrobes volume') ?? 70; } catch { /* the usual one then */ }
document.addEventListener('visibilitychange', () => { if (audio) document.hidden ? audio.suspend() : audio.resume(); });
function hear() {
  if (!speaker || audio.state !== 'running') return;
  const at = game._gameSound() / 4, count = 2 * game._gameSoundCount();
  if (count) speaker.postMessage(game.HEAPF32.slice(at, at + count));
}

function frame() {
  // One change of the pen for each frame, so that a quick tap is not lost.
  const event = input.events.shift();
  if (event) input.x = event.x, input.y = event.y;
  if (event) input.touching = event.type !== 'up';
  const result = check(game._gameFrame(+(event?.type === 'down'), +(event?.type === 'up'), +input.touching, input.x, input.y,
                                       input.keys | input.fresh, input.fresh));
  input.fresh = 0;
  hear();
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
  field: 'The field: walk with the arrow keys, X to talk and look. With a partner, hold W or the pen on the partner to search, then touch what shows up.',
  backup: 'Saving. Keep the page open.',
  excavation: 'The excavation: tap to break the rock, then rub the soil away with the pen. Lift it when the gauge fills up. Hold W to look through the soil, B to blow.',
  lab: 'The lab: touch an entry, then its name. The button above leads back.',
  battle: 'A battle: walk with the arrow keys, let the partners attack with Q and W, and yourself with X, Z, S and A. When both gauges are full, Q and W together start an Ultimate.',
  briefing: 'Before the first battle: press X or touch the lower screen to go on.',
  result: 'The battle is won: hold X to count faster, and press it to go on.',
  team: 'The team: drag Spectrobes between the list and the places above it. The tabs lead to the other page, the button in the corner back to the lab.',
  awakening: 'The awakening machine: arrows or the pen choose a fossil, a stroke upward puts it in. Then touch Talk and hold B to call it.',
  chambers: 'The incubator: turn the ring with the arrow keys or the pen, X goes into a chamber, Z back to the lab.',
  chamber: 'Inside a chamber: touch a Spectrobe to look at it, or a button for minerals, moving, custom parts and lights.',
  minerals: 'Minerals for the chamber: drag them onto the tray, then touch OK.',
  moving: 'Drag Spectrobes between the chamber, the team and the storage.',
  parts: 'Custom parts: turn the ring with the arrow keys or the pen, X takes one.',
  lights: 'The light of the chamber: turn the ring with the arrow keys or the pen, X takes one.',
  evolution: 'Rub the shell with the pen until it opens.',
  mobile: 'The phone: touch an entry, then its name. The button above leads back.',
  status: 'The team, one by one: the arrow keys turn the pages, Z leads back.',
  items: 'What you carry: touch a tab and an item. Z leads back.',
  gear: 'Your equipment: touch a place, then what goes into it.',
  squad: 'The team for a wireless battle. The button in the corner leads back.',
  stock: 'The stored Spectrobes: touch one to look at it, and touch the buttons to sort them.',
  rename: 'A new name: touch the letters, then OK.',
  viewer: 'Turn the model with the pen, and use the buttons to change its form, color and size.',
  cubes: 'The cubes: drag one from the list to the panel to read it.',
  card: 'The card reader: tap the four corners of the lower screen in the order of the card, then its three holes. Z leads back.',
  shop: 'The shop: touch what you want or drag it to the counter. The button in the corner leads back.',
  movie: 'A film. The demo ends with X or Enter.',
  credits: 'The credits. They end with a save.',
  slides: 'How fossils are cleaned: tap the lower screen when the arrow shows.',
  puzzle: 'Roll the ball in the middle and turn the ring around it on the lower screen, until the machine above opens.',
  course: 'The score of the course: press X or touch the lower screen to go on faster.',
  ultimate: 'An Ultimate attack. The battle goes on after it.',
  planets: 'The planets: touch one, then its name to look closer. X goes on in a conversation.',
};
// Where the player went from the field, in the numbers of map::Target
const parts = {};
// And from the lab's menu, in the numbers of app::LabScreen::Way
const labParts = {4: 'The list of Spectrobes'};

const placeNow = () => Object.keys(places).find(name => places[name] === game._gamePlace());

function sceneOver() {
  const from = game._gamePlace();
  // The book of the lab goes on in the story. The one of the button above opens again.
  if (from === places.book) {
    const left = game._gameNext();
    if (left > 0) return running = true, due = performance.now(), say(begun[placeNow()] ?? '');
  }
  if (from !== places.book) {
    const left = game._gameLeft();
    input.events.length = 0, input.touching = false;
    const connected = check(game._gameNext());
    due = performance.now();
    if (connected < 0) return;
    if (connected === 0) {
      // Back into the room, as after a scene that changed nothing
      if (from === places.field || from === places.lab) running = check(game._gameSkip()) > 0;
      else return openTitle(), running && say('That part is not connected yet. Back to the title.');
      return running && say(from === places.lab ? `${labParts[left] ?? 'That part'} is not connected yet, so the menu opens again.`
                                           : `${parts[left] ?? 'That part'} is not connected yet, so you are back in the room.`);
    }
    running = true;
    return say(begun[placeNow()] ?? '');
  }
  const at = game._malloc(20);
  game._gameBook(at);
  const [step, page, entry, names, list] = game.HEAP32.subarray(at / 4, at / 4 + 5);
  game._free(at);
  const opened = step === 2;
  openBook(opened ? [page, entry, names, list] : undefined);
  say(opened ? `You opened ${page ? 'special form' : 'family'} ${entry + 1}. Its 3D viewer opens from the book in the lab.`
             : 'You left the picture book, so it opens again.');
}

// As many pixels as the canvas has on this display
function fit() {
  const wanted = Math.max(1, Math.min(6, Math.ceil(canvas.clientWidth * devicePixelRatio / 256 - 0.05)));
  if (canvas.width !== 256 * wanted) scale = wanted, canvas.width = 256 * scale, canvas.height = (384 + gap) * scale;
}
const draw = () => (fit(), check(game._gameDraw(scale)));

// The settings of the picture stay in the browser.
const looks = ['samples', 'filtered', 'smooth', 'steady'];
function setLook() {
  const on = looks.map(name => $(name).checked);
  try { localStorage.setItem('spectrobes picture', JSON.stringify(on)); } catch { /* only for this visit then */ }
  game._gameSteady(+on[3]);
  if (check(game._gameLook(on[0] ? 4 : 0, +on[1], +on[2])) > 0 && running) draw();
}
try {
  JSON.parse(localStorage.getItem('spectrobes picture'))?.forEach((on, i) => { if (looks[i]) $(looks[i]).checked = on; });
} catch { /* the usual ones then */ }
for (const name of looks) $(name).addEventListener('change', () => game && setLook());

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
  setLook();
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
