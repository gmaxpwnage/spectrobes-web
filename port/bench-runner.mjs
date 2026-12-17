import { readFileSync } from "node:fs";
import { createHash, createDecipheriv } from "node:crypto";
import { gunzipSync } from "node:zlib";
import createRunner from "../site/spectrobes.mjs";

const rom = readFileSync(process.argv[2]);
function loadEngine() {
  if (process.env.SPECTROBES_WASM) return readFileSync(process.env.SPECTROBES_WASM);
  const pack = readFileSync("site/spectrobes.pack");
  const key = createHash("sha256").update(rom).digest();
  const decipher = createDecipheriv("aes-256-gcm", key, pack.subarray(0,12));
  decipher.setAuthTag(pack.subarray(-16));
  return gunzipSync(Buffer.concat([decipher.update(pack.subarray(12,-16)), decipher.final()]));
}
const wasmBinary = loadEngine();
export const runner = await createRunner({wasmBinary, noInitialRun:true, print() {}, printErr() {}});
runner.FS.writeFile("/game.nds", rom);
runner.FS.writeFile("/game.toml", readFileSync("site/game.toml"));
const result = runner.callMain(["--rom","/game.nds","--config","/game.toml","--freebios",
  "--generated-firmware","--boot","direct","--execution-model","faithful","--network","off",
  "--save-path","/game.sav","--no-coverage-manifest"]);
if (result) throw Error("Boot failed (" + result + ")");
