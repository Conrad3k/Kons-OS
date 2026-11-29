// The K1 wallpaper "Glina" (docs/WYGLAD.md "Tapety"): long tilted paper sheets whose edges come
// down from the top and bend out at the bottom-right corner, a warm lit wall on each edge and a soft
// shadow on the sheet below. Matte edges, no glow. Clouds drift very slowly in the sky reflection.
//
// Any screen: the root crops with xMaxYMax slice, so the bottom-right corner (where the sheets bend
// out) is the screen's corner on every shape, even where size queries do not apply. One layout per
// shape of the box (a row of LAYOUTS) is then picked by aspect-ratio queries: a phone held upright
// gets a narrow strip on the right, a wide monitor keeps the sheets out of the middle.
const W = 1600
const H = 1000

// One shape of the scene's box, width / height.
type Layout = {
  name: string
  // Aspect ratio range the layout is shown for (BASE: the range it was drawn for, shown without a query).
  from: number
  to: number
  // The aspect the layout is drawn for: sets how much of the 1600 x 1000 scene is visible.
  aspect: number
  // How far into the screen the sheets reach, 1 = as on a 16:10 laptop.
  reach: number
}

// Shown where size queries do not apply; the root crop still keeps its sheets in the corner.
const BASE: Layout = { name: 'laptop', from: 1.2, to: 2, aspect: 1.5, reach: 1 }

// Each takes over from BASE inside its own range.
const BY_QUERY: readonly Layout[] = [
  { name: 'phone', from: 0, to: 0.75, aspect: 0.55, reach: 0.8 },
  { name: 'upright', from: 0.75, to: 1.2, aspect: 0.95, reach: 0.9 },
  { name: 'wide', from: 2, to: Infinity, aspect: 2.2, reach: 0.62 },
]

const LAYOUTS: readonly Layout[] = [BASE, ...BY_QUERY]

// Back to front, as parts of the visible width measured from the right edge: where the edge leaves
// the top, where it leaves the bottom (the 16:10 design: 1010 -> 1330 ... 1405 -> 1572 of 1600).
const SHEETS: readonly [number, number][] = [
  [0.369, 0.169],
  [0.281, 0.113],
  [0.197, 0.063],
  [0.122, 0.018],
]

// Clouds as parts of the visible box from its top-left corner: x, y, half width, half height.
type Cloud = readonly [number, number, number, number]

// Two groups drifting against each other: high in the sky and low.
const CLOUDS: readonly [readonly Cloud[], readonly Cloud[]] = [
  [
    [0.26, 0.18, 0.2, 0.07],
    [0.47, 0.12, 0.14, 0.05],
  ],
  [
    [0.16, 0.76, 0.18, 0.06],
    [0.56, 0.62, 0.13, 0.044],
  ],
]

// The part of the 1600 x 1000 scene a box of this aspect shows, cropped from the bottom-right.
function visible(aspect: number): { left: number; top: number; width: number; height: number } {
  if (aspect < W / H) {
    return { left: W - H * aspect, top: 0, width: H * aspect, height: H }
  }
  return { left: 0, top: H - W / aspect, width: W, height: W / aspect }
}

const r = (n: number): string => n.toFixed(0)

function edge(top: number, bottom: number, y0: number, sway: number): string {
  const h = H - y0
  return `M${r(top)} ${r(y0)}C${r(top - 30 * sway)} ${r(y0 + h * 0.42)} ${r(top + 40 * sway)} ${r(y0 + h * 0.8)} ${r(bottom)} ${H}`
}

function sheets(layout: Layout): string {
  const box = visible(layout.aspect)
  // The sheets come down from the top of the tallest box the layout is shown for.
  const y0 = visible(Math.max(layout.from, 0.01)).top
  const sway = box.width / W

  return SHEETS.map(([top, bottom], i) => {
    const line = edge(W - top * layout.reach * box.width, W - bottom * layout.reach * box.width, y0, sway)
    const d = `${line}L${W} ${H}L${W} ${r(y0)}Z`
    return [
      `<path class="shadow" filter="url(#soft)" transform="translate(-16 6)" d="${d}"/>`,
      `<path fill="url(#g${i})" d="${d}"/>`,
      `<path class="wall w${i}" d="${line}"/>`,
    ].join('')
  }).join('\n')
}

function clouds(layout: Layout): string {
  const box = visible(layout.aspect)
  const one = ([x, y, rx, ry]: Cloud): string =>
    `<ellipse class="cloud" cx="${r(box.left + x * box.width)}" cy="${r(box.top + y * box.height)}" ` +
    `rx="${r(rx * box.width)}" ry="${r(ry * Math.max(box.width, box.height))}"/>`
  const [high, low] = CLOUDS
  return `<g class="drift">${high.map(one).join('')}</g><g class="drift2">${low.map(one).join('')}</g>`
}

function layer(layout: Layout): string {
  return `<g class="l-${layout.name}"><g filter="url(#haze)">${clouds(layout)}</g>\n${sheets(layout)}</g>`
}

// Aspect ratio as a CSS ratio, e.g. 0.75 -> 75/100.
const ratio = (n: number): string => `${Math.round(n * 100)}/100`

// BASE shows without a query; each other layout takes over inside its own range. Every rule sets all
// layouts, so where two ranges touch the later rule alone decides.
function queries(): string {
  const only = (shown: Layout): string =>
    `${LAYOUTS.filter(l => l !== shown).map(l => `.l-${l.name}`).join(', ')} { display: none; } .l-${shown.name} { display: inline; }`
  const rules = BY_QUERY.map(l => {
    const parts = [
      l.from > 0 ? `(min-aspect-ratio: ${ratio(l.from)})` : '',
      Number.isFinite(l.to) ? `(max-aspect-ratio: ${ratio(l.to)})` : '',
    ]
    return `@media ${parts.filter(p => p !== '').join(' and ')} { ${only(l)} }`
  })
  return [only(BASE), ...rules].join('\n')
}

const gradients = SHEETS.map(
  (_, i) =>
    `<linearGradient id="g${i}" x1="0" y1="0" x2="0.35" y2="1">` +
    `<stop offset="0" class="sky${i}"/><stop offset="1" class="s${i}"/></linearGradient>`,
).join('')

const CSS = `
svg { --bg0: #1a1512; --bg1: #2a1d17; --cloud: #e9a88b;
  --s0: #5c3324; --s1: #8f4a31; --s2: #b55c3e; --s3: #d97757;
  --k0: #74412e; --k1: #a65a3d; --k2: #c9714f; --k3: #e9a88b;
  --w0: #8a5039; --w1: #c06a49; --w2: #e08d6c; --w3: #f1c2aa; --sh: #0d0806; }
@media (prefers-color-scheme: light) {
  svg { --bg0: #f3efe8; --bg1: #e6ddd0; --cloud: #ffffff;
    --s0: #ead6c8; --s1: #e9b89f; --s2: #d97757; --s3: #bc5a37;
    --k0: #f4e7dc; --k1: #f0cdb9; --k2: #e59474; --k3: #cf6c49;
    --w0: #f7eee6; --w1: #f6dccd; --w2: #efb397; --w3: #e9a88b; --sh: #6b4a3a; }
}
.bg0 { stop-color: var(--bg0); } .bg1 { stop-color: var(--bg1); }
.s0 { stop-color: var(--s0); } .s1 { stop-color: var(--s1); } .s2 { stop-color: var(--s2); } .s3 { stop-color: var(--s3); }
.sky0 { stop-color: var(--k0); } .sky1 { stop-color: var(--k1); } .sky2 { stop-color: var(--k2); } .sky3 { stop-color: var(--k3); }
.wall { fill: none; stroke-width: 7; stroke-linecap: round; }
.w0 { stroke: var(--w0); } .w1 { stroke: var(--w1); } .w2 { stroke: var(--w2); } .w3 { stroke: var(--w3); }
.shadow { fill: var(--sh); opacity: 0.45; }
.cloud { fill: var(--cloud); opacity: 0.07; }
.drift { animation: drift 240s ease-in-out infinite alternate; }
.drift2 { animation: drift 320s ease-in-out infinite alternate-reverse; }
@keyframes drift { from { transform: translateX(-60px); } to { transform: translateX(80px); } }
${queries()}
`

export const SCENE = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} ${H}" preserveAspectRatio="xMaxYMax slice">
<style>${CSS}</style>
<defs>
<linearGradient id="bg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" class="bg0"/><stop offset="1" class="bg1"/></linearGradient>
${gradients}
<filter id="soft" x="-10%" y="-10%" width="120%" height="120%"><feGaussianBlur stdDeviation="14"/></filter>
<filter id="haze" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="40"/></filter>
</defs>
<rect width="${W}" height="${H}" fill="url(#bg)"/>
${LAYOUTS.map(layer).join('\n')}
</svg>`
