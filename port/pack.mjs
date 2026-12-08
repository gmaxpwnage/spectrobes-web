import { readFile, writeFile } from "node:fs/promises";
import { gzipSync } from "node:zlib";
import { createHash, createCipheriv, randomBytes } from "node:crypto";

const [romFile, wasmFile, outFile] = process.argv.slice(2);
if (!outFile) throw Error("Usage: node pack.mjs <game.nds> <module.wasm> <output.pack>");
const rom = await readFile(romFile);
if (createHash("sha1").update(rom).digest("hex") !== "114121829efdb64d4cc8cb178f0af1a32cdfe30a")
  throw Error("Spectrobes USA ROM mismatch.");
const iv = randomBytes(12);
const cipher = createCipheriv("aes-256-gcm",createHash("sha256").update(rom).digest(),iv);
const compressed = gzipSync(await readFile(wasmFile),{level:9});
await writeFile(outFile, Buffer.concat([iv,cipher.update(compressed),cipher.final(),cipher.getAuthTag()]));
