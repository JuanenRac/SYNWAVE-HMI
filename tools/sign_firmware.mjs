// =============================================================================
// SYNWAVE - tools/sign_firmware.mjs
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Writes <image>.sha256 and <image>.sig next to the application image of the screen, with the Ed25519 private key of
// the SYNWAVE packages, kept outside every repository. The signature is the one the screen checks:
// "synwave-pkg/1|hmi|<version>|<sha256>".
//
//   node tools/sign_firmware.mjs --key /path/outside/key.pem synwave-hmi-X.Y.Z-esp32p4-app.bin
import { createHash, createPrivateKey, sign } from "node:crypto";
import { readFileSync, writeFileSync } from "node:fs";
import { basename } from "node:path";

const [flag, keyFile, ...images] = process.argv.slice(2);
if (flag !== "--key" || !keyFile || images.length === 0) {
  console.error("usage: node tools/sign_firmware.mjs --key <private-key.pem> <synwave-hmi-X.Y.Z-esp32p4-app.bin> [...]");
  process.exit(2);
}
const key = createPrivateKey(readFileSync(keyFile));
for (const file of images) {
  const match = /^synwave-hmi-((?:[0-9]+\.){2,3}[0-9]+)-esp32p4-app\.bin$/.exec(basename(file));
  if (match === null) throw new Error(`not an application image of the screen: ${basename(file)}`);
  const digest = createHash("sha256").update(readFileSync(file)).digest("hex");
  const signature = sign(null, Buffer.from(`synwave-pkg/1|hmi|${match[1]}|${digest}`), key).toString("hex");
  writeFileSync(`${file}.sha256`, `${digest}  ${basename(file)}\n`);
  writeFileSync(`${file}.sig`, `${signature}\n`);
  console.log(`signed ${basename(file)}`);
}
