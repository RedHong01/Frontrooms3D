
// =====================================================================================================
// EGRESS live sheet (game visual line, 2026-11-12; Red's "C+D", interaction line's wayfinding/20_design.md section 8): the
// words and fixed blocks of the live evacuation plan, pre-rendered with A.12's own generator (this file is appended to
// Tools/print/ink/art_from_graphic/placard/tutorial_placard.swift lines 1-846, read and never edited: faces TeX Gyre
// Heros, caps, tracking, inks, the legend and alarm block functions) at the live print's texel density: 4096 x 2048 over
// the 432 x 279 mm sheet, the stretch pack_evac_plan.py gives the landing prints (6 px/mm padded to 1676 rows, then
// 4096 x 2048), so a patch lands texel for texel on FrontRoomsEgressSheetDraw's raster.
//   words   coverage (R8, 0-255) of each word, white on nothing; the runtime picks the ink (print, red, white).
//   bands   A.12's fixed blocks as coverage layers per ink (print, red, white), cut into bands of rows with ink: the
//           legend and the alarm block's words of each state (full / phase 0, as the landing sheets), the SECURITY DESK
//           pictogram and the padlock; the legend's WALL ARROWS swatch as colour (RGBA).
// Usage: Tools/lookdev/egress_live_words.sh [outdir] -> Prop_EvacPlan_Live_Words.png (R8), Prop_EvacPlan_Live_Swatch.png
// (RGBA), Prop_EvacPlan_Live_Layout.json; default outdir Assets/Resources/Surfaces/Textures.
// No new face and no new word: every string is A.12's (signed by the narrative line), the scale values (1/8", 3/32",
// 1/16", 1/32") in A.12's own "SCALE: ..." note form; English only (another language: a copy of the three files under
// Resources/WorldText/<code>/, the pack held with the graphic line).
// =====================================================================================================
let SX = 4096.0 / 432.0                     // texels per mm across
let SY = 2048.0 * 6.0 / 1676.0              // texels per mm down (1674 art rows of 1676 padded rows in 2048)
let OY = 2048.0 / 1676.0                    // the top padding row: sheet y 0 mm sits this many texels below the top
let PAD = 3                                 // texels of clear round every word in the atlas
let SRGB = CGColorSpace(name: CGColorSpace.sRGB)!

struct WordOut { var key: String; var style: String; var x = 0; var y = 0; var w = 0; var h = 0; var ox = 0.0; var oy = 0.0; var adv = 0.0; var cap = 0.0; var rot = 0.0; var pix: [UInt8] = [] }
struct BlockOut { var key: String; var x = 0; var y = 0; var w = 0; var h = 0; var tx = 0; var ty = 0; var mmx = 0.0; var mmy = 0.0; var pix: [UInt8] = [] }

func newContext(_ pw: Int, _ ph: Int) -> CGContext {
  let c = CGContext(data: nil, width: pw, height: ph, bitsPerComponent: 8, bytesPerRow: pw * 4, space: SRGB, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.interpolationQuality = .high; c.setShouldAntialias(true); c.setAllowsFontSmoothing(false)
  c.clear(CGRect(x: 0, y: 0, width: pw, height: ph))
  return c }

// The line text() draws (same font, size, kern and colour attribute), for its glyph-path bounds.
func lineOf(_ s: String, cap: Double, face: Face, track: Double) -> CTLine {
  let (d, r, _) = faceOf(face)
  let f = CTFontCreateWithFontDescriptor(d, cap / r, nil)
  return CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [NSAttributedString.Key(kCTFontAttributeName as String): f, NSAttributedString.Key(kCTKernAttributeName as String): track, NSAttributedString.Key("CTForegroundColorFromContext"): true])) }

// One word as coverage: text() itself draws it (A.12's path), at origin (0, 0) mm, then rasterised at SX x SY with the
// origin on a whole texel so placement at run time is a whole-texel offset.
func word(_ s: String, style: String, cap: Double, face: Face = .bold, track: Double = 0, rot: Double = 0) -> WordOut {
  let line = lineOf(s, cap: cap, face: face, track: track)
  let gb = CTLineGetBoundsWithOptions(line, [.useGlyphPathBounds])
  let adv = Double(CTLineGetTypographicBounds(line, nil, nil, nil)) - track
  // the ink box in text space (x right, y up from the baseline), padded half a millimetre
  let x0 = Double(gb.minX) - 0.5, x1 = Double(gb.maxX) + 0.5, yUp0 = Double(gb.minY) - 0.5, yUp1 = Double(gb.maxY) + 0.5
  // to sheet space (y down): rot 0 -> x, -y; rot -90 (text() rotates the canvas by -90 deg) -> (x, y) = (yUp, -x)... computed from corners
  let a = rot * .pi / 180, ca = cos(a), sa = sin(a)
  func toSheet(_ tx: Double, _ tyUp: Double) -> (Double, Double) { let px = tx, py = -tyUp; return (px * ca - py * sa, px * sa + py * ca) }
  let corners = [toSheet(x0, yUp0), toSheet(x1, yUp0), toSheet(x0, yUp1), toSheet(x1, yUp1)]
  let mx0 = corners.map { $0.0 }.min()!, mx1 = corners.map { $0.0 }.max()!, my0 = corners.map { $0.1 }.min()!, my1 = corners.map { $0.1 }.max()!
  let tl = Int(floor(mx0 * SX)) - PAD, tr = Int(ceil(mx1 * SX)) + PAD, tt = Int(floor(my0 * SY)) - PAD, tb = Int(ceil(my1 * SY)) + PAD
  let pw = tr - tl, ph = tb - tt
  let start = items.count
  _ = text(s, 0, 0, cap: cap, face: face, track: track, ink: .print, rot: rot)
  let its = Array(items[start...]); items.removeLast(items.count - start); texts.removeLast()
  let c = newContext(pw, ph)
  c.translateBy(x: 0, y: CGFloat(ph)); c.scaleBy(x: 1, y: -1)           // y down, texels
  c.translateBy(x: CGFloat(-tl), y: CGFloat(-tt)); c.scaleBy(x: SX, y: SY)   // mm, origin at texel (-tl, -tt) of the patch
  c.setFillColor(red: 1, green: 1, blue: 1, alpha: 1); c.setStrokeColor(red: 1, green: 1, blue: 1, alpha: 1)
  for it in its { it.draw(c) }
  let d = c.data!.assumingMemoryBound(to: UInt8.self)
  var pix = [UInt8](repeating: 0, count: pw * ph)
  for y in 0..<ph { for x in 0..<pw { pix[y * pw + x] = d[(y * pw + x) * 4 + 3] } }
  return WordOut(key: s, style: style, w: pw, h: ph, ox: Double(-tl), oy: Double(-tt), adv: adv, cap: cap, rot: rot, pix: pix) }

// A fixed block, as coverage layers in the order the runtime composites them over the paper (print, red, white): the
// items one of A.12's functions adds, at its own place on the sheet, on the print's texel grid. A layer's coverage is its
// own items, cleared where a later item of another ink covers them (the padlock's paper insert, the TV's screen), so
// compositing print, red, white in turn gives A.12's sheet. Each layer is cut into bands (rows with ink, cropped to
// their ink) so the atlas holds ink, not paper. skip: item indices (from the block's first) drawn elsewhere (the swatch).
struct Band { var block: String; var ink: String; var tx: Int; var ty: Int; var w: Int; var h: Int; var pix: [UInt8]; var x = 0; var y = 0 }
func blockLayers(_ key: String, _ mx0: Double, _ my0: Double, _ mx1: Double, _ my1: Double, skip: Set<Int> = [], _ draw: () -> Void) -> [Band] {
  let start = items.count, tstart = texts.count
  draw()
  let its = Array(items[start...]); items.removeLast(items.count - start); texts.removeLast(texts.count - tstart)
  let tl = Int(floor(mx0 * SX)), tr = Int(ceil(mx1 * SX)), tt = Int(floor(OY + my0 * SY)), tb = Int(ceil(OY + my1 * SY))
  let pw = tr - tl, ph = tb - tt
  var out: [Band] = []
  for (ink, name) in [(Ink.print, "print"), (Ink.red, "red"), (Ink.white, "white")] {
    guard its.enumerated().contains(where: { !skip.contains($0.offset) && $0.element.ink == ink }) else { continue }
    let c = newContext(pw, ph)
    c.translateBy(x: 0, y: CGFloat(ph)); c.scaleBy(x: 1, y: -1)
    c.translateBy(x: CGFloat(-tl), y: CGFloat(-tt) + CGFloat(OY)); c.scaleBy(x: SX, y: SY)
    PAINTMODE = "lit"
    var seen = false
    for (i, it) in its.enumerated() where !skip.contains(i) && it.ink != .phos && it.ink != .tint {
      if it.ink == ink { seen = true; c.setBlendMode(.normal); c.setFillColor(red: 1, green: 1, blue: 1, alpha: 1); c.setStrokeColor(red: 1, green: 1, blue: 1, alpha: 1); it.draw(c) }
      else if seen { c.setBlendMode(.clear); it.draw(c) } }   // a later item of another ink covers this layer there
    c.setBlendMode(.normal)
    let d = c.data!.assumingMemoryBound(to: UInt8.self)
    // bands: runs of rows holding ink (gaps of up to 3 rows joined), each cropped to its columns with ink
    var y = 0
    while y < ph {
      var any = false
      for x in 0..<pw where d[(y * pw + x) * 4 + 3] > 0 { any = true; break }
      if !any { y += 1; continue }
      var y1 = y, gap = 0, yy = y
      while yy < ph {
        var r = false
        for x in 0..<pw where d[(yy * pw + x) * 4 + 3] > 0 { r = true; break }
        if r { y1 = yy; gap = 0 } else { gap += 1; if gap > 3 { break } }
        yy += 1 }
      // columns with ink in these rows; runs apart by 32 empty columns or more are bands of their own (the alarm's two columns)
      var col = [Bool](repeating: false, count: pw)
      for ry in y...y1 { for x in 0..<pw where d[(ry * pw + x) * 4 + 3] > 0 { col[x] = true } }
      var x = 0
      while x < pw {
        if !col[x] { x += 1; continue }
        var x1 = x, xx = x, empty = 0
        while xx < pw { if col[xx] { x1 = xx; empty = 0 } else { empty += 1; if empty >= 32 { break } }; xx += 1 }
        // a band wider than the atlas (the alarm block's rule, 2428 texels) goes in pieces of at most 2000
        var px0 = x
        while px0 <= x1 {
          let bw = min(2000, x1 - px0 + 1), bh = y1 - y + 1
          var pix = [UInt8](repeating: 0, count: bw * bh)
          for ry in 0..<bh { for cx in 0..<bw { pix[ry * bw + cx] = d[((y + ry) * pw + px0 + cx) * 4 + 3] } }
          out.append(Band(block: key, ink: name, tx: tl + px0, ty: tt + y, w: bw, h: bh, pix: pix))
          px0 += bw }
        x = x1 + 1 }
      y = y1 + 1 } }
  return out }

// The legend's WALL ARROWS swatch as colour (swatch(): legend/flow.png's K00 column at 1/25, drawn into its 15 mm box);
// its keyline is in the print layer. RGBA, opaque, on the print's texel grid.
func swatchPatch(_ x: Double, _ y: Double, _ w: Double, _ h: Double) -> (Int, Int, Int, Int, [UInt8]) {
  let tl = Int(floor(x * SX)), tr = Int(ceil((x + w) * SX)), tt = Int(floor(OY + y * SY)), tb = Int(ceil(OY + (y + h) * SY))
  let pw = tr - tl, ph = tb - tt
  let c = newContext(pw, ph)
  c.translateBy(x: 0, y: CGFloat(ph)); c.scaleBy(x: 1, y: -1)
  c.translateBy(x: CGFloat(-tl), y: CGFloat(-tt) + CGFloat(OY)); c.scaleBy(x: SX, y: SY)
  c.saveGState(); c.translateBy(x: x, y: y + h); c.scaleBy(x: 1, y: -1); c.interpolationQuality = .high
  c.draw(SWATCH, in: CGRect(x: 0, y: 0, width: w, height: h)); c.restoreGState()
  let d = c.data!.assumingMemoryBound(to: UInt8.self)
  var pix = [UInt8](repeating: 0, count: pw * ph * 4)
  for i in 0..<(pw * ph) { let a = Int(d[i * 4 + 3]); if a == 0 { continue }
    for k in 0..<3 { pix[i * 4 + k] = UInt8(min(255, (Int(d[i * 4 + k]) * 255 + a / 2) / a)) }; pix[i * 4 + 3] = UInt8(a) }
  return (tl, tt, pw, ph, pix) }

// Shelf packing, widest atlas row 4096 texels; heights sorted.
func pack(_ sizes: [(Int, Int)], width: Int) -> ([(Int, Int)], Int) {
  let order = sizes.indices.sorted { sizes[$0].1 != sizes[$1].1 ? sizes[$0].1 > sizes[$1].1 : sizes[$0].0 > sizes[$1].0 }
  var pos = [(Int, Int)](repeating: (0, 0), count: sizes.count)
  var x = 0, y = 0, rowH = 0
  for i in order {
    let (w, h) = sizes[i]
    precondition(w <= width, "a piece \(w) wide does not fit the atlas's \(width)")
    if x + w > width { x = 0; y += rowH + 2; rowH = 0 }
    pos[i] = (x, y); x += w + 2; rowH = max(rowH, h) }
  return (pos, y + rowH) }

func writePNG(_ path: String, _ pix: [UInt8], _ w: Int, _ h: Int, gray: Bool) {
  var data = pix
  let cs = gray ? CGColorSpaceCreateDeviceGray() : SRGB
  let info: UInt32 = gray ? CGImageAlphaInfo.none.rawValue : CGImageAlphaInfo.last.rawValue
  let provider = CGDataProvider(data: Data(bytes: &data, count: data.count) as CFData)!
  let img = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: gray ? 8 : 32, bytesPerRow: w * (gray ? 1 : 4), space: cs, bitmapInfo: CGBitmapInfo(rawValue: info), provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
  let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, UTType.png.identifier as CFString, 1, nil)!
  CGImageDestinationAddImage(d, img, nil); CGImageDestinationFinalize(d) }

let outDir = CommandLine.arguments[1]
var words: [WordOut] = []
let levels = ["LEVEL 0"] + (1...9).map { "LEVEL B\($0)" } + ["LEVEL B10+"]
let digits = (0...9).map { "\($0)" }
// header (sheet(): EVACUATION PLAN at x 20 and the floor token right-aligned at 412, baseline 37, cap 15, track 0.6)
words.append(word("EVACUATION PLAN", style: "head", cap: 15, track: 0.6))
words.append(word("LEVEL 0", style: "head", cap: 15, track: 0.6))
words.append(word("LEVEL B", style: "head", cap: 15, track: 0.6))
for g in digits + ["+"] { words.append(word(g, style: "head", cap: 15, track: 0.6)) }
// title block (sheet(): cap 3.6, track 0.15; a sheet whose token is longer than 8 characters sets all three cells at 3.2)
for (style, cap) in [("tb36", 3.6), ("tb32", 3.2)] {
  words.append(word("LEVEL 0", style: style, cap: cap, track: 0.15))
  words.append(word("LEVEL B", style: style, cap: cap, track: 0.15))
  words.append(word("+", style: style, cap: cap, track: 0.15))
  words.append(word("SHEET A-", style: style, cap: cap, track: 0.15))
  words.append(word("PRINTED 11/89", style: style, cap: cap, track: 0.15))
  for g in digits { words.append(word(g, style: style, cap: cap, track: 0.15)) } }
// plan words (sheet A: YOU ARE HERE 5.0 / 0.2 red; EXIT 5.0 / 0.4 red; SECURITY DESK 3.6 / 0.3; stairPlan DN 2.8)
words.append(word("YOU ARE HERE", style: "yah", cap: 5.0, track: 0.2))
words.append(word("EXIT", style: "exit", cap: 5.0, track: 0.4))
words.append(word("SECURITY DESK", style: "desk", cap: 3.6, track: 0.3))
words.append(word("DN", style: "dn", cap: 2.8))
// grid bubbles (sheet B: cap 3.0 in a 3.4 mm ring; letters without I and O, numbers 1-99 of two tabular digits)
for ch in "ABCDEFGHJKLMNPQRSTUVWXYZ" { words.append(word(String(ch), style: "bub", cap: 3.0)) }
for g in digits { words.append(word(g, style: "bub", cap: 3.0)) }
// match line (v3 / sheet B: cap 3.0, track 0.3; along a horizontal line, and turned -90 deg along a vertical one as v3 sets it)
for (style, rot) in [("ml", 0.0), ("mlv", -90.0)] {
  words.append(word("MATCH LINE — SEE SHEET A-", style: style, cap: 3.0, track: 0.3, rot: rot))
  for g in digits { words.append(word(g, style: style, cap: 3.0, track: 0.3, rot: rot)) } }
// notes (notes(): Heros 2.8 mm, track 0.2) and the north arrow's N (north(): cap 3.2)
for s in ["SCALE: 1/8\" = 1'-0\"", "SCALE: 3/32\" = 1'-0\"", "SCALE: 1/16\" = 1'-0\"", "SCALE: 1/32\" = 1'-0\"", "THIS FLOOR MAY DIFFER FROM PLAN"] { words.append(word(s, style: "note", cap: 2.8, face: .reg, track: 0.2)) }
words.append(word("N", style: "north", cap: 3.2))

// Kerning check for the composed numbers: CoreText's own pen positions for prefix + digits against prefix advance +
// digit advances (+ track each); any difference is written to the json (kern) for the runtime.
var kern: [[String: Any]] = []
for (style, prefix, cap, track, face) in [("tb36", "SHEET A-", 3.6, 0.15, Face.bold), ("tb32", "SHEET A-", 3.2, 0.15, Face.bold), ("ml", "MATCH LINE — SEE SHEET A-", 3.0, 0.3, Face.bold), ("bub", "", 3.0, 0.0, Face.bold),
                                           ("head", "LEVEL B", 15.0, 0.6, Face.bold), ("tb36", "LEVEL B", 3.6, 0.15, Face.bold), ("tb32", "LEVEL B", 3.2, 0.15, Face.bold)] {
  func adv(_ s: String) -> Double { Double(CTLineGetTypographicBounds(lineOf(s, cap: cap, face: face, track: track), nil, nil, nil)) }
  var worst = 0.0
  for n in 0...100 {
    let ds = n == 100 ? "10+" : "\(n)"
    let whole = adv(prefix + ds)
    var sum = prefix.isEmpty ? 0 : adv(prefix)
    for ch in ds { sum += adv(String(ch)) }
    let delta = whole - sum
    if abs(delta) > abs(worst) { worst = delta }
    if abs(delta) > 0.005 { kern.append(["style": style, "text": ds, "mm": (delta * 1000).rounded() / 1000]) } }
  print("kern \(style): worst \(String(format: "%.4f", worst)) mm over 0-99") }

// fixed blocks, each from A.12's own function at its own place on the sheet; the legend's item 1 is the swatch image
// (legend(): text LEGEND, then swatch()'s image and keyline), drawn apart as colour
var bands: [Band] = []
bands += blockLayers("legend_full", 296, 46, 414, 168, skip: [1]) { legend(lock: false, arrows: true) }
bands += blockLayers("legend_phase0", 296, 46, 414, 168, skip: [1]) { legend(lock: false, phase0: true, arrows: true) }
// the alarm block's red field is drawn by the runtime (rect 20, 208, 268 x 51 mm), so only its white words and rule here
bands += blockLayers("alarm_full", 20, 208, 288, 259, skip: [0]) { alarmBlock() }
bands += blockLayers("alarm_phase0", 20, 208, 288, 259, skip: [0]) { alarmBlock(line4: ["EXIT BY STAIR,", "ONE FLOOR DOWN."]) }
// plan symbols at the sheet origin, placed by offset at run time: the SECURITY DESK pictogram (station(), 14 mm wide:
// box x 0-14, y 0-8.75 mm) and the padlock (padlock(), 5.5 mm wide, centred on 0, 0: the plan's 1.0 m doors are 5.2 mm)
bands += blockLayers("station_icon", -0.5, -0.5, 14.5, 9.5) { station(0, 0, 14) }
bands += blockLayers("padlock", -3.4, -3.7, 3.4, 3.2) { padlock(0, 0, 5.5) }
// the swatch rows: full sheet at ty 154, Phase 0 at 125 (legend(): swatch(lx + 2.5, ty - 6.3, 15, 15))
let swFull = swatchPatch(302.5, 147.7, 15, 15), swPh0 = swatchPatch(302.5, 118.7, 15, 15)

// atlases: words and bands share one R8 atlas (2048 wide); the two swatches one small RGBA
var sizes = words.map { ($0.w, $0.h) } + bands.map { ($0.w, $0.h) }
let (wpos, wh) = pack(sizes, width: 2048)
let WA = 2048, HA = (wh + 3) / 4 * 4
var wpix = [UInt8](repeating: 0, count: WA * HA)
for (i, wo) in words.enumerated() {
  words[i].x = wpos[i].0; words[i].y = wpos[i].1
  for y in 0..<wo.h { for x in 0..<wo.w { wpix[(wpos[i].1 + y) * WA + wpos[i].0 + x] = wo.pix[y * wo.w + x] } } }
for (j, bo) in bands.enumerated() {
  let i = words.count + j
  bands[j].x = wpos[i].0; bands[j].y = wpos[i].1
  for y in 0..<bo.h { for x in 0..<bo.w { wpix[(wpos[i].1 + y) * WA + wpos[i].0 + x] = bo.pix[y * bo.w + x] } } }
writePNG(outDir + "/Prop_EvacPlan_Live_Words.png", wpix, WA, HA, gray: true)
let SWW = max(swFull.2, swPh0.2), SWH = swFull.3 + 2 + swPh0.3
var spix = [UInt8](repeating: 0, count: SWW * SWH * 4)
for (oy, sw) in [(0, swFull), (swFull.3 + 2, swPh0)] { for y in 0..<sw.3 { for x in 0..<sw.2 { for k in 0..<4 { spix[((oy + y) * SWW + x) * 4 + k] = sw.4[(y * sw.2 + x) * 4 + k] } } } }
writePNG(outDir + "/Prop_EvacPlan_Live_Swatch.png", spix, SWW, SWH, gray: false)
func r4(_ v: Double) -> Double { (v * 10000).rounded() / 10000 }
let manifest: [String: Any] = [
  "version": 1, "source": "Tools/lookdev/egress_live_words.sh: tutorial_placard.swift 1-846 (A.12, graphic line) + egress_live_words.swift (game visual line)",
  "sheetMm": [W, H], "texelsPerMm": [r4(SX), r4(SY)], "topRows": r4(OY), "printSize": [4096, 2048],
  "wordsAtlas": [WA, HA], "swatchAtlas": [SWW, SWH],
  "words": words.map { ["key": $0.key, "style": $0.style, "rect": [$0.x, $0.y, $0.w, $0.h], "origin": [$0.ox, $0.oy], "adv": r4($0.adv), "cap": $0.cap, "rot": $0.rot] as [String: Any] },
  "bands": bands.map { ["block": $0.block, "ink": $0.ink, "rect": [$0.x, $0.y, $0.w, $0.h], "texel": [$0.tx, $0.ty]] as [String: Any] },
  "swatches": [["block": "legend_full", "rect": [0, 0, swFull.2, swFull.3], "texel": [swFull.0, swFull.1]], ["block": "legend_phase0", "rect": [0, swFull.3 + 2, swPh0.2, swPh0.3], "texel": [swPh0.0, swPh0.1]]],
  "kern": kern]
let mdata = try! JSONSerialization.data(withJSONObject: manifest, options: [.prettyPrinted, .sortedKeys])
try! mdata.write(to: URL(fileURLWithPath: outDir + "/Prop_EvacPlan_Live_Layout.json"))
print("words \(words.count) + bands \(bands.count) in \(WA) x \(HA) (used rows \(wh)); swatch \(SWW) x \(SWH); kern entries \(kern.count)")
