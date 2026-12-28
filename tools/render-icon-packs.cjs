/* Regenerate the in-game PNG atlases from the pinned SVG sources.
 * Dependencies: resvg-js 2.6.2, lucide-static 0.468.0, phosphor core 2.1.1,
 * heroicons 2.2.0 and Tabler 3.31.0, installed outside the mod.
 * Run from the project: node tools/render-icon-packs.cjs /path/to/node_modules
 */
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(__dirname, '..');
if (!process.argv[2]) throw Error('Pass the external node_modules directory.');
const modules = path.resolve(process.argv[2]);
const { Resvg } = require(path.join(modules, '@resvg/resvg-js'));
const svgSource = path.join(root, 'assets/icons/packs');
const resources = path.join(root, 'resources');
fs.mkdirSync(svgSource, { recursive: true });

const read = (...segments) => fs.readFileSync(path.join(modules, ...segments), 'utf8');
const lucide = JSON.parse(read('lucide-static', 'icon-nodes.json'));
const tabler = JSON.parse(read('@tabler/icons', 'tabler-nodes-outline.json'));
// One semantic translation per family. Packs match the intended action, not a
// uniform stroke-width change. Keep the enum order in the atlas cells.
const motifs = {
  Dropper: ['pipette','eyedropper','eye-dropper','color-picker'],
  Optimize: ['minimize-2','arrows-in','arrows-pointing-in','arrows-minimize'],
  Keyframe: ['diamond','diamond','sparkles','keyframes'],
  Physics: ['orbit','planet','globe-alt','atom-2'],
  Object: ['box','cube','cube','box-multiple'],
  Pattern: ['layout-grid','circles-four','squares-2x2','matrix'],
  Rhythm: ['audio-waveform','waveform','musical-note','wave-sine'],
  Inspect: ['search-check','magnifying-glass','magnifying-glass-circle','zoom-scan'],
  Template: ['files','files','document-duplicate','template'],
  Bend: ['spline','bezier-curve','arrow-uturn-right','vector-bezier'],
  Ribbon: ['waypoints','path','share','vector'],
  Reference: ['image','image-square','photo','photo-square-rounded'],
  PackX: ['align-horizontal-distribute-center','align-center-horizontal','arrows-right-left','layout-distribute-horizontal'],
  Batch: ['list-checks','list-checks','clipboard-document-list','list-details'],
  Onion: ['sliders-horizontal','sliders-horizontal','adjustments-horizontal','adjustments-horizontal'],
  Layers: ['layers','stack','square-3-stack-3d','layers-intersect'],
  PackY: ['align-vertical-distribute-center','align-center-vertical','arrows-up-down','layout-distribute-vertical'],
  Workspace: ['panels-top-left','layout','window','layout-dashboard'],
  Lock: ['lock-keyhole','lock-key','lock-closed','lock-square-rounded'],
  Unlock: ['lock-keyhole-open','lock-key-open','lock-open','lock-open-2'],
  Play: ['play','play','play','player-play'],
  Pause: ['pause','pause','pause','player-pause'],
  Stop: ['square','stop','stop','player-stop'],
  Previous: ['skip-back','skip-back','backward','player-skip-back'],
  Next: ['skip-forward','skip-forward','forward','player-skip-forward'],
  Gear: ['settings','gear-six','cog-6-tooth','settings-2'],
  ZoomIn: ['zoom-in','magnifying-glass-plus','magnifying-glass-plus','zoom-in-area'],
  ZoomOut: ['zoom-out','magnifying-glass-minus','magnifying-glass-minus','zoom-out-area'],
  Record: ['circle-dot','record','viewfinder-circle','circle-dot'],
  Preview: ['monitor-play','television-simple','play-circle','video'],
  Eye: ['eye','eye','eye','scan-eye'],
  Remove: ['trash-2','trash','trash','trash-x'],
  Detach: ['unlink','link-break','link-slash','unlink'],
  ThreeD: ['blocks','cube-focus','cube-transparent','cube-3d-sphere'],
  EyeOff: ['eye-off','eye-slash','eye-slash','eye-off'],
  Copy: ['copy','copy','document-duplicate','copy'],
  Paste: ['clipboard-paste','clipboard-text','clipboard-document','clipboard-text'],
  Reset: ['rotate-ccw','arrow-counter-clockwise','arrow-path','refresh'],
  Update: ['download','download-simple','arrow-down-tray','download'],
  Link: ['external-link','arrow-square-out','arrow-top-right-on-square','external-link'],
  Credits: ['users-round','users-three','user-group','users-group'],
};
const header = fs.readFileSync(path.join(root, 'src/EditorGlyphs.hpp'), 'utf8');
const order = header.match(/enum class Icon\s*\{([^}]+)\}/)[1].split(',').map(s => s.trim()).filter(Boolean);
if (order.length !== Object.keys(motifs).length || order.some(item => !motifs[item])) throw Error('Atlas and Icon enum are out of sync.');
const escape = (text) => String(text).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&apos;'})[c]);
function outline(nodes, name, weight, viewBox = '0 0 24 24') {
  if (!nodes) throw Error('Unknown outline icon: ' + name);
  const elements = nodes.map(([node, attrs]) =>
    '<' + node + ' ' + Object.entries(attrs).filter(([k]) => !['key', 'class'].includes(k)).map(([k,v]) => k + '="' + escape(v) + '"').join(' ') + '/>'
  ).join('');
  return { viewBox, content: '<g fill="none" stroke="#fff" stroke-width="' + weight + '" stroke-linecap="round" stroke-linejoin="round">' + elements + '</g>' };
}
function external(folder, name) {
  const data = read(folder, name + '.svg');
  const match = data.match(/<svg\b([^>]+)>([\s\S]*?)<\/svg>/);
  if (!match) throw Error('Invalid SVG: ' + name);
  return { viewBox: match[1].match(/viewBox="([^"]+)"/)[1], content: match[2].replace(/currentColor/g, '#fff') };
}
function phon(name, accent) {
  const icon = external('@phosphor-icons/core/assets/duotone', name + '-duotone');
  const layer = /<[^>]+\bopacity="0?\.2"[^>]*\/>/g;
  icon.content = accent ? (icon.content.match(layer) || []).join('').replace(/opacity="0?\.2"/g, 'opacity="0.68"') :
    icon.content.replace(layer, '');
  icon.content = '<g fill="#fff">' + icon.content + '</g>';
  return icon;
}
const packs = {
  'outline': ids => outline(lucide[ids[0]], ids[0], 2.05),
  'duotone': ids => phon(ids[1], false),
  'duotone-accent': ids => phon(ids[1], true),
  'solid': ids => {
    if (ids[2] === 'sparkles') return { viewBox: '0 0 24 24', content: '<path fill="#fff" d="M10.59 1.59a2 2 0 0 1 2.82 0l9 9a2 2 0 0 1 0 2.82l-9 9a2 2 0 0 1-2.82 0l-9-9a2 2 0 0 1 0-2.82Z"/>' };
    const svg = external('heroicons/24/solid', ids[2]);
    svg.content = '<g fill="#fff">' + svg.content + '</g>';
    return svg;
  },
  'technical': ids => outline(tabler[ids[3]], ids[3], 2.05),
};
for (const [style, lookup] of Object.entries(packs)) {
  const cols = 8, unit = 64, gap = 4;
  const h = Math.ceil(order.length / cols) * unit;
  const tiles = order.map((item, i) => {
    const svg = lookup(motifs[item]);
    return '<svg x="' + (i % cols * unit + gap) + '" y="' + (Math.floor(i / cols) * unit + gap) +
      '" width="56" height="56" viewBox="' + svg.viewBox + '">' + svg.content + '</svg>';
  });
  const svg = '<svg xmlns="http://www.w3.org/2000/svg" width="' + cols * unit + '" height="' + h + '" viewBox="0 0 ' +
    (cols * unit) + ' ' + h + '">\n' + tiles.join('\n') + '\n</svg>\n';
  fs.writeFileSync(path.join(svgSource, style + '.svg'), svg);
  fs.writeFileSync(path.join(resources, 'editor-icons-' + style + '.png'), new Resvg(svg).render().asPng());
}
const credits = ['lucide-static','@phosphor-icons/core','heroicons','@tabler/icons'].map(name =>
  name + '\n' + read(name, 'LICENSE').trim());
fs.writeFileSync(path.join(resources, 'Editor-Icons-Licenses.txt'),
  'Artwork used in the Editor Tools SVG icon packs:\n\n' + credits.join('\n\n--------------------\n\n') + '\n');
