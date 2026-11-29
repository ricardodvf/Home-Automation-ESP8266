// Generates atlas.html (every asset at 1:1, at fixed offsets for cropping) and mock.html (screens with
// simulated live values, as the base station would draw them). Colours are exact in RGB565.
import { writeFileSync } from 'node:fs';

const C = {
  bg: '#101010', card: '#282828', cardHi: '#383838', header: '#181818',
  text: '#F8FCF8', muted: '#A0A0A0', dim: '#606060',
  amber: '#F8B020', teal: '#28C8C0', blue: '#4890F8', green: '#30D070', red: '#F85050',
  purple: '#B070F8', yellow: '#F8D040', orange: '#F89030', pink: '#F8B0C8', soil: '#C08850',
  feed: '#103838',
};
const FONT = `font-family="Segoe UI, sans-serif"`;

// ---- icons, drawn in a 48x48 box ---------------------------------------------------------------------------------
const icons = {
  climate: `
    <path d="M18 8 a5 5 0 0 1 10 0 v20 a9 9 0 1 1 -10 0 z" fill="none" stroke="${C.text}" stroke-width="3"/>
    <rect x="21" y="16" width="4" height="18" rx="2" fill="${C.red}"/>
    <circle cx="23" cy="36" r="5" fill="${C.red}"/>
    <g stroke="${C.blue}" stroke-width="2.5" stroke-linecap="round"><path d="M40 4v16M33 8l14 8M33 16l14-8"/></g>`,
  garden: `
    <path d="M24 43 V24" stroke="${C.green}" stroke-width="3.5" stroke-linecap="round"/>
    <path d="M24 31 C14 31 7 25 7 16 C17 16 24 22 24 31Z" fill="${C.green}"/>
    <path d="M24 25 C24 14 31 7 41 7 C41 18 34 25 24 25Z" fill="${C.green}"/>
    <path d="M10 44 H38" stroke="${C.soil}" stroke-width="4" stroke-linecap="round"/>`,
  fish: `
    <path d="M33 24 L46 14 V34 Z" fill="${C.orange}"/>
    <path d="M18 15 Q24 6 31 15 Z" fill="${C.amber}"/>
    <ellipse cx="21" cy="24" rx="15" ry="10" fill="${C.orange}"/>
    <circle cx="13" cy="22" r="2.2" fill="${C.bg}"/>
    <circle cx="6" cy="9" r="2.6" fill="none" stroke="${C.teal}" stroke-width="1.8"/>
    <circle cx="11" cy="3.5" r="1.6" fill="none" stroke="${C.teal}" stroke-width="1.5"/>
    <path d="M3 42 q5 -4 10 0 t10 0 t10 0 t10 0" stroke="${C.teal}" stroke-width="2.5" fill="none" stroke-linecap="round"/>`,
  bulb: `
    <path d="M24 4 A14 14 0 0 1 32 29.5 V33 H16 V29.5 A14 14 0 0 1 24 4 Z" fill="${C.amber}"/>
    <path d="M16 18 a8 8 0 0 1 6 -7" stroke="${C.text}" stroke-width="2.5" fill="none" stroke-linecap="round"/>
    <rect x="17" y="35" width="14" height="3.5" rx="1.75" fill="${C.muted}"/>
    <rect x="19" y="40.5" width="10" height="3.5" rx="1.75" fill="${C.muted}"/>`,
  chick: `
    <ellipse cx="21" cy="30" rx="15" ry="12" fill="${C.yellow}"/>
    <circle cx="30" cy="15" r="9" fill="${C.yellow}"/>
    <circle cx="32" cy="13" r="1.8" fill="${C.bg}"/>
    <path d="M38 14 L45 16.5 L38 19 Z" fill="${C.orange}"/>
    <path d="M10 28 q9 -5 15 4 q-9 4 -15 -4z" fill="${C.amber}"/>
    <path d="M17 42 v4 M25 42 v4" stroke="${C.orange}" stroke-width="2.5" stroke-linecap="round"/>`,
  bed: `
    <rect x="4" y="10" width="5" height="32" rx="2.5" fill="${C.muted}"/>
    <rect x="9" y="17" width="13" height="8" rx="3.5" fill="${C.text}"/>
    <rect x="9" y="25" width="35" height="11" rx="2.5" fill="${C.blue}"/>
    <rect x="4" y="35" width="40" height="4" rx="2" fill="${C.muted}"/>
    <rect x="39" y="35" width="5" height="8" rx="2.5" fill="${C.muted}"/>`,
  cat: `
    <path d="M8 22 L9 4 L21 12 Z M40 22 L39 4 L27 12 Z" fill="${C.purple}"/>
    <ellipse cx="24" cy="27" rx="17" ry="15" fill="${C.purple}"/>
    <ellipse cx="17" cy="25" rx="2.2" ry="3" fill="${C.bg}"/>
    <ellipse cx="31" cy="25" rx="2.2" ry="3" fill="${C.bg}"/>
    <path d="M22 31 h4 l-2 2.5z" fill="${C.pink}"/>
    <path d="M2 31 h10 M3 36 l10 -2 M46 31 h-10 M45 36 l-10 -2" stroke="${C.text}" stroke-width="1.5" stroke-linecap="round"/>`,
  back: `
    <path d="M18 10 L6 22 L18 34 M6 22 H30 a10 10 0 0 1 10 10 V40" stroke="${C.text}" stroke-width="4.5" fill="none"
      stroke-linecap="round" stroke-linejoin="round"/>`,
  garage: `
    <path d="M4 20 L24 7 L44 20" stroke="${C.muted}" stroke-width="4" fill="none" stroke-linecap="round" stroke-linejoin="round"/>
    <rect x="10" y="21" width="28" height="23" rx="2.5" fill="${C.blue}"/>
    <path d="M10 28.5 H38 M10 36 H38" stroke="${C.card}" stroke-width="2.2"/>`,
  add: `
    <circle cx="24" cy="24" r="18" fill="none" stroke="${C.muted}" stroke-width="3" stroke-dasharray="6 4.5"/>
    <path d="M24 15 V33 M15 24 H33" stroke="${C.muted}" stroke-width="4" stroke-linecap="round"/>`,
  food: `
    <g transform="rotate(-28 22 26)">
      <rect x="12" y="13" width="20" height="29" rx="4" fill="${C.teal}"/>
      <rect x="12" y="23" width="20" height="8" fill="${C.amber}"/>
      <rect x="10" y="7" width="24" height="7" rx="2" fill="${C.text}"/>
    </g>
    <circle cx="38" cy="30" r="2.2" fill="${C.amber}"/><circle cx="43" cy="37" r="1.9" fill="${C.amber}"/>
    <circle cx="37" cy="41" r="1.7" fill="${C.amber}"/><circle cx="44" cy="45" r="1.5" fill="${C.amber}"/>`,
};
const icon = (name, x, y, size = 48) =>
  `<g transform="translate(${x} ${y}) scale(${size / 48})">${icons[name]}</g>`;

// ---- layout (keep in sync with the sketch) -----------------------------------------------------------------------
// 2x2 grid under the 28 px header; touch splits at x=160, y=134.
const TILES = [
  { x: 6, y: 34 }, { x: 163, y: 34 },   // upper left, upper right
  { x: 6, y: 137 }, { x: 163, y: 137 }, // lower left, lower right
];
const TW = 151, TH = 97, R = 12;

const text = (s, x, y, size, fill, weight = 600, anchor = 'start') =>
  `<text x="${x}" y="${y}" ${FONT} font-size="${size}" font-weight="${weight}" fill="${fill}" text-anchor="${anchor}">${s}</text>`;
const card = (x, y, w, h, fill = C.card) =>
  `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${R}" fill="${fill}"/>`;
const screen = (body) =>
  `<svg width="320" height="240" xmlns="http://www.w3.org/2000/svg">
     <rect width="320" height="240" fill="${C.bg}"/>
     <rect width="320" height="28" fill="${C.header}"/>${body}</svg>`;

// Main menu: 3x2 grid, touch splits at x=108/213, y=134.
const MENU = [
  { x: 6, y: 34 }, { x: 111, y: 34 }, { x: 216, y: 34 },
  { x: 6, y: 137 }, { x: 111, y: 137 }, { x: 216, y: 137 },
];
const MW = 98;
// Main menu tile: icon in a tinted circle, label underneath; "soon" tiles get a badge and a dimmer label.
const menuTile = ({ x, y }, iconName, label, tint, soon = false) => `
  ${card(x, y, MW, TH)}
  <circle cx="${x + MW / 2}" cy="${y + 38}" r="26" fill="${tint}"/>
  ${icon(iconName, x + MW / 2 - 18, y + 20, 36)}
  ${text(label, x + MW / 2, y + 85, 12, soon ? C.muted : C.text, 600, 'middle')}
  ${soon ? `<rect x="${x + MW - 38}" y="${y + 6}" width="32" height="13" rx="6.5" fill="${C.cardHi}"/>
    ${text('SOON', x + MW - 22, y + 16, 8, C.muted, 700, 'middle')}` : ''}`;

// Room tile (lights/temperature screens): small icon + name at the top; the sketch draws in the rest.
const roomTile = ({ x, y }, iconName, label) => `
  ${card(x, y, TW, TH)}
  ${icon(iconName, x + 10, y + 10, 28)}
  ${text(label, x + 44, y + 29, 12, C.text)}`;

const backTile = ({ x, y }, label = 'Back') => `
  ${card(x, y, TW, TH, C.cardHi)}
  ${icon('back', x + TW / 2 - 18, y + 20, 36)}
  ${text(label, x + TW / 2, y + 82, 13, C.text, 600, 'middle')}`;

const tint = (hex) => hex + '33'; // 20 % accent over the card (flattened when rendered)

const screens = {
  homemenu2: screen(
    menuTile(MENU[0], 'climate', 'Climate', tint(C.red)) +
    menuTile(MENU[1], 'fish', 'Fish Tank', tint(C.teal)) +
    menuTile(MENU[2], 'bulb', 'Lights', tint(C.amber)) +
    menuTile(MENU[3], 'garden', 'Garden', tint(C.green), true) +
    menuTile(MENU[4], 'garage', 'Garage', tint(C.blue), true) +
    menuTile(MENU[5], 'add', 'Add module', C.cardHi, true)),
  lightsmenu: screen(
    roomTile(TILES[0], 'chick', 'Chicken Room') +
    roomTile(TILES[1], 'bed', 'Master Bedroom') +
    roomTile(TILES[2], 'cat', "Ashley's Room") +
    backTile(TILES[3])),
  temperatures: screen(
    roomTile(TILES[0], 'chick', 'Chicken Room') +
    roomTile(TILES[1], 'fish', 'Fish Tank') +
    roomTile(TILES[2], 'cat', "Ashley's Room") +
    backTile(TILES[3])),
  FishMenu: screen(`
    ${card(6, 34, 94, 97, C.cardHi)}
    ${icon('back', 31, 50, 32)}
    ${text('Home', 53, 112, 13, C.text, 600, 'middle')}
    ${card(106, 34, 208, 97, C.feed)}
    <circle cx="150" cy="82" r="30" fill="${tint(C.teal)}"/>
    ${icon('food', 127, 59, 46)}
    ${text('Feed fish', 194, 78, 20, C.text, 700)}
    ${text('Pump pauses 10 min', 194, 98, 11, C.teal, 600)}
    ${[['TEMPERATURE', 6], ['PUMP', 112], ['FEED TIMER', 218]].map(([l, x]) => `
      ${card(x, 137, 96, 97)}
      ${text(l, x + 48, 157, 10, C.muted, 700, 'middle')}`).join('')}`),
  startup: `<svg width="320" height="240" xmlns="http://www.w3.org/2000/svg">
    <defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#101010"/><stop offset="1" stop-color="#282828"/></linearGradient></defs>
    <rect width="320" height="240" fill="url(#g)"/>
    <g stroke="${C.cardHi}" stroke-width="2" fill="none">
      <path d="M30 205 L80 172 L125 214 L165 160 L215 178 M80 172 L165 160 M125 214 L215 178"/></g>
    ${[[30, 205], [80, 172], [125, 214], [165, 160]].map(([x, y]) =>
      `<circle cx="${x}" cy="${y}" r="5" fill="${C.blue}"/><circle cx="${x}" cy="${y}" r="9" fill="${C.blue}" opacity="0.2"/>`).join('')}
    <path d="M210 160 L258 120 L306 160 V222 H210 Z" fill="${C.card}" stroke="${C.blue}" stroke-width="5" stroke-linejoin="round"/>
    <g stroke="${C.amber}" stroke-width="4.5" fill="none" stroke-linecap="round">
      <path d="M240 186 a26 26 0 0 1 36 0"/><path d="M247 195 a15 15 0 0 1 22 0"/></g>
    <circle cx="258" cy="204" r="4.5" fill="${C.amber}"/>
  </svg>`,
};

// 54x54 light state buttons (state, not action): on = lit, off = dark ring, offline = dashed + slash.
const power = (col) => `
  <path d="M27 14 V27" stroke="${col}" stroke-width="3.5" stroke-linecap="round"/>
  <path d="M19.5 19.5 a11 11 0 1 0 15 0" stroke="${col}" stroke-width="3.5" fill="none" stroke-linecap="round"/>`;
const btn = (body) => `<svg width="54" height="54" xmlns="http://www.w3.org/2000/svg"><rect width="54" height="54" fill="${C.card}"/>${body}</svg>`;
const buttons = {
  onbutton: btn(`<circle cx="27" cy="27" r="25" fill="${tint(C.amber)}"/><circle cx="27" cy="27" r="20" fill="${C.amber}"/>${power(C.bg)}`),
  offbutton: btn(`<circle cx="27" cy="27" r="20" fill="none" stroke="${C.muted}" stroke-width="3"/>${power(C.muted)}`),
  offline: btn(`<circle cx="27" cy="27" r="20" fill="none" stroke="${C.dim}" stroke-width="3" stroke-dasharray="5 4"/>
    ${power(C.dim)}<path d="M14 40 L40 14" stroke="${C.red}" stroke-width="3.5" stroke-linecap="round"/>`),
};
const wifiArcs = (col) => `
  <g stroke="${col}" stroke-width="3" fill="none" stroke-linecap="round">
    <path d="M9 11 a17 17 0 0 1 24 0"/><path d="M13.5 15.5 a10.5 10.5 0 0 1 15 0"/></g>
  <circle cx="21" cy="21" r="2.6" fill="${col}"/>`;
const wifi = {
  wifi: `<svg width="42" height="28" xmlns="http://www.w3.org/2000/svg"><rect width="42" height="28" fill="${C.header}"/>${wifiArcs(C.teal)}</svg>`,
  wifi_off: `<svg width="42" height="28" xmlns="http://www.w3.org/2000/svg"><rect width="42" height="28" fill="${C.header}"/>${wifiArcs(C.dim)}
    <path d="M10 5 L32 25" stroke="${C.red}" stroke-width="3" stroke-linecap="round"/></svg>`,
};

// ---- atlas: every asset at a known offset ---------------------------------------------------------------------------
const atlas = [];
const place = (name, svg, x, y, w, h) => atlas.push({ name, svg, x, y, w, h });
Object.entries(screens).forEach(([n, s], i) => place(n, s, i * 330, 0, 320, 240));
Object.entries(buttons).forEach(([n, s], i) => place(n, s, i * 64, 260, 54, 54));
Object.entries(wifi).forEach(([n, s], i) => place(n, s, 200 + i * 52, 260, 42, 28));

const page = (items, w, h) => `<!doctype html><html><head><meta charset="utf-8"><style>
  html,body{margin:0;background:#000;width:${w}px;height:${h}px;overflow:hidden}
  div{position:absolute;line-height:0}</style></head><body>
  ${items.map((a) => `<div style="left:${a.x}px;top:${a.y}px">${a.svg}</div>`).join('\n')}</body></html>`;

writeFileSync('atlas.html', page(atlas, 1650, 320));
writeFileSync('atlas.json', JSON.stringify(atlas.map(({ name, x, y, w, h }) => ({ name, x, y, w, h }))));

// ---- mock-ups: screens with the header and live values the sketch draws -----------------------------------------
const head = (title) => `${wifi.wifi.replace('<svg', '<svg x="0" y="0"')}
  ${text(title, 48, 19, 13, C.text, 400)}`;
const overlay = (svgScreen, extra) => svgScreen.replace('</svg>', extra + '</svg>');
const bigValue = (cx, cy, v, unit, col = C.text) =>
  `${text(v, cx, cy, 30, col, 700, 'middle')}${unit ? text(unit, cx + 8 + v.length * 8.5, cy - 10, 12, C.muted, 600) : ''}`;
const btnAt = (name, x, y) => buttons[name].replace('<svg', `<svg x="${x}" y="${y}"`);

const mocks = [
  ['Startup', overlay(screens.startup, `${text('Base for Home Automation', 12, 26, 14, C.text, 700)}
     ${text('Connecting ....', 12, 48, 12, C.text, 400)}${text('Connected to NETGEAR50', 12, 66, 12, C.text, 400)}
     ${text('IP address: 192.168.1.40', 12, 84, 12, C.text, 400)}`)],
  ['Main menu', overlay(screens.homemenu2, head('MAIN MENU'))],
  ['Lights', overlay(screens.lightsmenu, head('LIGHT MENU') +
     btnAt('onbutton', 6 + TW - 64, 34 + 33) + btnAt('offbutton', 163 + TW - 64, 34 + 33) + btnAt('offline', 6 + TW - 64, 137 + 33) +
     text('On', 18, 34 + 80, 12, C.amber, 600) + text('Off', 175, 34 + 80, 12, C.muted, 600) + text('Offline', 18, 137 + 80, 12, C.dim, 600))],
  ['Temperatures', overlay(screens.temperatures, head('TEMPERATURE VIEW') +
     bigValue(6 + TW / 2, 34 + 78, '72', '°F') + bigValue(163 + TW / 2, 34 + 78, '76', '°F') +
     bigValue(6 + TW / 2, 137 + 78, '--', '', C.dim))],
  ['Fish tank', overlay(screens.FishMenu, head('DATE:29/11/2026  10:42:17') +
     bigValue(54, 205, '76', '°F') + text('Running', 160, 202, 16, C.green, 700, 'middle') + text('0 s', 266, 202, 18, C.text, 700, 'middle'))],
  ['Fish tank (feeding)', overlay(screens.FishMenu, head('DATE:29/11/2026  10:45:03') +
     bigValue(54, 205, '76', '°F') + text('Feeding', 160, 202, 16, C.purple, 700, 'middle') + text('540 s', 266, 202, 18, C.text, 700, 'middle'))],
];
const S = 2; // preview scale
const mockItems = mocks.map(([label, svg], i) => {
  const col = i % 3, row = Math.floor(i / 3);
  const x = 20 + col * (320 * S + 30), y = 40 + row * (240 * S + 60);
  return { x, y, svg: `<div style="color:#ccc;font:600 16px Segoe UI;position:absolute;top:-26px;line-height:normal">${label}</div>
    ${svg.replace('<svg width="320" height="240"', `<svg width="${320 * S}" height="${240 * S}" viewBox="0 0 320 240"`)}` };
});
writeFileSync('mock.html', page(mockItems, 20 + 3 * (320 * S + 30), 40 + 2 * (240 * S + 60)).replace('background:#000', 'background:#0a0a0a'));
console.log('ok', atlas.length, 'assets');
