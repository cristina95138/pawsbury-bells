// Builds the GitHub Pages copy of the game into docs/.
// index.html is written as a page fragment (the form Claude artifacts use), so this
// wraps it in a full HTML document and copies the bundled libraries next to it.
// Run with: node build-site.js
const fs = require('fs');
const path = require('path');

const root = __dirname;
const out = path.join(root, 'docs');
const game = fs.readFileSync(path.join(root, 'index.html'), 'utf8');

const page = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,">
<meta name="description" content="Paws Before Dawn: a cozy 3D two-cat co-op adventure. Play on one keyboard or online with a friend.">
</head>
<body>
${game}
</body>
</html>
`;

fs.mkdirSync(path.join(out, 'vendor'), { recursive: true });
fs.writeFileSync(path.join(out, 'index.html'), page);
for (const f of ['three.min.js', 'three.LICENSE', 'peerjs.min.js', 'peerjs.LICENSE']) {
  fs.copyFileSync(path.join(root, 'vendor', f), path.join(out, 'vendor', f));
}
// tell GitHub Pages to serve the files as they are
fs.writeFileSync(path.join(out, '.nojekyll'), '');
console.log('Built docs/index.html');
