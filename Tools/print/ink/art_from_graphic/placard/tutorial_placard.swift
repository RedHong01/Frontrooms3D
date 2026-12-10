import Foundation
import CoreGraphics
import CoreText
import ImageIO
import UniformTypeIdentifiers
// Tutorial placard options A/B/C (平面视觉, 2026-10-22). Same sheet, faces and render path as
// Tools/print/ink/art_from_graphic/placard/placard.swift: 432 x 279 mm, units mm, y down, 6 px/mm print.
// Strings here are DRAFT placeholders (narrative owns them). Usage: tutorial_placard <outdir> <A|B|C>
let W = 432.0, H = 279.0
let FONT = "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D/Assets/Fonts/Period1990/TeXGyre/"
func font(_ file: String) -> CTFontDescriptor { (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: FONT + file) as CFURL) as! [CTFontDescriptor])[0] }
let BOLD = font("texgyreheros-bold.otf"), REG = font("texgyreheros-regular.otf"), CNB = font("texgyreheroscn-bold.otf")
func capRatio(_ d: CTFontDescriptor) -> Double { Double(CTFontGetCapHeight(CTFontCreateWithFontDescriptor(d, 100, nil))) / 100 }
let capB = capRatio(BOLD), capR = capRatio(REG), capC = capRatio(CNB)
// ---------------- world text in the player's language (Red 2026-11-03, 叙事设计 chat: "所有的diegetic narratives 需要adapt 语言的变化";
// research/narrative/95_world_text_localization.md, frame A: the same 1990 US sheet, its words in the language). CLI lang=<code>.
// Words come from the game's own tables (Assets/Resources/Language/<code>.txt), so the sheet and its TEXT panel say the same thing;
// the transcript (examine.json) keeps the English keys the TEXT panel translates at run time. Faces per script: WORLD_TYPE.md.
var LANG = "en"
var TABLE: [String: String] = [:]
var OVR: [String: String] = [:]          // words this sheet splits differently from the tables (derived from signed rows, never new words)
var MISSING = Set<String>()
var TRANSLATED = Set<String>()          // words already in the language (a wrapped piece, a looked-up row): never looked up again
let LANGDIR = "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D/Assets/Resources/Language/"
func loadTable(_ code: String) {
  guard let raw = try? String(contentsOfFile: LANGDIR + code + ".txt", encoding: .utf8) else { FileHandle.standardError.write("no table for \(code)\n".data(using: .utf8)!); return }
  for line in raw.split(separator: "\n", omittingEmptySubsequences: true) where !line.hasPrefix("#") {
    let f = line.split(separator: "\t", maxSplits: 2, omittingEmptySubsequences: false)
    if f.count >= 2 && !f[1].isEmpty { TABLE[String(f[0])] = String(f[1]) } }
  // Parts of signed rows: " · " joins (both sides split the same way), a head before " (" or "（", halves at ", " / "，" and ": " / "：".
  for (en, tx) in TABLE {
    let ep = en.components(separatedBy: " · "), tp = tx.components(separatedBy: " · ")
    if ep.count > 1 && ep.count == tp.count { for (a, b) in zip(ep, tp) where TABLE[a] == nil && OVR[a] == nil { OVR[a] = b } } }
  for (en, tx) in TABLE.merging(OVR, uniquingKeysWith: { a, _ in a }) {
    if let r = en.range(of: " ("), let z = tx.range(of: "（") ?? tx.range(of: " ("), OVR[String(en[..<r.lowerBound])] == nil, TABLE[String(en[..<r.lowerBound])] == nil {
      OVR[String(en[..<r.lowerBound])] = String(tx[..<z.lowerBound]) }
    for (es, zs0) in [(", ", tx.contains("、") ? "、" : "，"), (": ", "：")] {
      let zs = tx.contains(zs0) ? zs0 : (es == ": " && tx.contains(" : ") ? " : " : es)
      let e2 = en.components(separatedBy: es), t2 = tx.components(separatedBy: zs)
      if e2.count == 2 && t2.count == 2 {
        if OVR[e2[0] + es.trimmingCharacters(in: .whitespaces)] == nil { OVR[e2[0] + es.trimmingCharacters(in: .whitespaces)] = t2[0] + zs.trimmingCharacters(in: .whitespaces) }
        if TABLE[e2[0]] == nil && OVR[e2[0]] == nil { OVR[e2[0]] = t2[0] }
        if TABLE[e2[1]] == nil && OVR[e2[1]] == nil { OVR[e2[1]] = t2[1] } } } } }
// Line pitch: Latin caps keep the sheet's pitch; CJK, set at the same body, needs about 1.3 em (7.6 mm at cap 5 -> 9.0 mm).
// Greedy wrap at spaces (CJK: between any two characters, never before closing punctuation), two lines at most.
func wrap(_ s: String, maxw: Double, cap: Double, face: Face, track: Double) -> [String] {
  TRANSLATED.insert(s)
  func measure(_ t: String, cap: Double, face: Face, track: Double) -> Double { TRANSLATED.insert(t); return measureRaw(t, cap: cap, face: face, track: track) }
  if measure(s, cap: cap, face: face, track: track) <= maxw { return [s] }
  let cjk = CJK.contains(LANG) && LANG != "ko"
  let units: [String] = cjk ? s.map { String($0) } : s.components(separatedBy: " ")
  var lines: [String] = [], cur = ""
  for u in units {
    let next = cur.isEmpty ? u : (cjk ? cur + u : cur + " " + u)
    if measure(next, cap: cap, face: face, track: track) <= maxw || cur.isEmpty || (cjk && "，。、：；）」".contains(u)) { cur = next } else { lines.append(cur); cur = u } }
  if !cur.isEmpty { lines.append(cur) }
  if lines.count > 2 { let half = units.count / 2; let j = cjk ? "" : " "; lines = [units[..<half].joined(separator: j), units[half...].joined(separator: j)] }
  if cjk && lines.count == 2 {   // a JIS break inside a word reads awkwardly: take the last break after 。、，：； that still fits
    var best: Int? = nil
    for i in 1..<units.count where "。、，：；".contains(units[i - 1]) {
      if measure(units[..<i].joined(), cap: cap, face: face, track: track) <= maxw && measure(units[i...].joined(), cap: cap, face: face, track: track) <= maxw { best = i } }
    // None at full width: the most even such break that fits at 85 % (长体; rowFit narrows both lines alike), as the Latin
    // rows take their phrase break (12-09, ja line 3: …暗くなったら、/ その場を…, never …暗くなった / ら、その場を…).
    if best == nil { var m = maxw / 0.85
      for i in 1..<units.count where "。、，：；".contains(units[i - 1]) {
        let w = max(measure(units[..<i].joined(), cap: cap, face: face, track: track), measure(units[i...].joined(), cap: cap, face: face, track: track))
        if w <= m { m = w; best = i } } }
    if let i = best { lines = [units[..<i].joined(), units[i...].joined()] } }
  for l in lines { TRANSLATED.insert(l) }
  return lines }
func lp(_ d: Double) -> Double { CJK.contains(LANG) ? (d * 1.18 * 10).rounded() / 10 : d }
// The sheet's word for a string: tokens (numbers, N, single letters) stay; LEVEL B{n} uses the HUD's floor row.
func T(_ s: String) -> String {
  if LANG == "en" || s.isEmpty || TRANSLATED.contains(s) { return s }
  if s.allSatisfy({ $0.isNumber || $0 == " " || $0 == "+" }) || s.count == 1 { return s }
  if let o = OVR[s] { TRANSLATED.insert(o); return o }
  if let t = TABLE[s] { TRANSLATED.insert(t); return t }
  if s.hasPrefix("LEVEL B"), let row = TABLE["LEVEL B{0}"] { return row.replacingOccurrences(of: "{0}", with: String(s.dropFirst(7))) }
  if s.contains(" · ") { return s.components(separatedBy: " · ").map { T($0) }.joined(separator: " · ") }
  if s == "YOU ARE" || s == "HERE" { return s }   // English halves, measured for the layout only; another language draws the whole row
  MISSING.insert(s); return s }
let CJK: Set<String> = ["zh-Hans", "zh-Hant", "ja", "ko"]
// zh-Hans signs: 黑体 (Noto Sans SC = Source Han Sans SC, OFL 1.1), Heros Bold -> 700, Heros -> 400, Heros Cn Bold -> 700 (CJK is not condensed).
let SC_SANS = NSString(string: "~/Library/Fonts/NotoSansSC-VariableFont_wght.ttf").expandingTildeInPath
let CJK_SRC = NSString(string: "~/FrontRoomsInteractionWork/settings/localization/fonts/src/").expandingTildeInPath + "/"
// ru signs: PT Sans (ParaType, OFL 1.1, drawn from the Soviet-era public grotesques; downloaded 11-10 on Red's word, kept
// outside the repo, only pixels ship): Heros Bold -> PT Sans Bold, Heros -> PT Sans Regular, Heros Cn Bold -> PT Sans Narrow Bold.
let PT_SANS = NSString(string: "~/FrontRoomsVisualWork/iconography/fonts_world/ptsans/").expandingTildeInPath + "/"
let RU_BOLD = PT_SANS + "PT_Sans-Web-Bold.ttf", RU_REG = PT_SANS + "PT_Sans-Web-Regular.ttf", RU_COND = PT_SANS + "PT_Sans-Narrow-Web-Bold.ttf"
func varFont(_ path: String, _ weight: Double) -> CTFontDescriptor {
  let base = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: path) as CFURL) as! [CTFontDescriptor])[0]
  return CTFontDescriptorCreateCopyWithAttributes(base, [kCTFontVariationAttribute as String: [0x77676874: weight]] as CFDictionary) }
var CJK_BOLD: CTFontDescriptor? = nil, CJK_REG: CTFontDescriptor? = nil
var RU_DESC: CTFontDescriptor? = nil, RU_REG_DESC: CTFontDescriptor? = nil, RU_COND_DESC: CTFontDescriptor? = nil
func faceOf(_ face: Face) -> (CTFontDescriptor, Double, String) {
  let r = face == .bold ? capB : face == .reg ? capR : capC
  if LANG == "ru", let b = RU_DESC, let g = RU_REG_DESC, let c = RU_COND_DESC {
    let d = face == .bold ? b : face == .reg ? g : c
    return (d, capRatio(d), face == .bold ? "PT Sans Bold" : face == .reg ? "PT Sans" : "PT Sans Narrow Bold") }
  if CJK.contains(LANG), let b = CJK_BOLD, let g = CJK_REG { return (face == .reg ? g : b, 0.70, face == .reg ? "Noto Sans CJK 400" : "Noto Sans CJK 700") }
  return (face == .bold ? BOLD : face == .reg ? REG : CNB, r, face == .bold ? "Heros Bold" : face == .reg ? "Heros" : "Heros Cn Bold") }
enum Ink { case print, red, white, tint, phos }   // phos: a phosphor field, invisible as ink; it only seeds the underprint
enum Face { case bold, reg, cond }
struct Item { var draw: (CGContext) -> Void; var ink: Ink; var glow: Bool }
var items: [Item] = []
var GLOW = false                       // items added while true also go to the glow mask
struct Callout { var n: Int; var rule: String; var x: Double; var y: Double; var note: String }
var callouts: [Callout] = []
struct TextRec { var s: String; var cap: Double; var x: Double; var base: Double; var w: Double; var face: String }
var texts: [TextRec] = []
// EXAMINE hand-off (research/inspect/10_design.md §3.8): reading-order transcript ('\u{1}' = a glow line) and readable regions
var transcript: [String] = []
func tr(_ s: String, glow: Bool = false) { transcript.append((glow ? "\u{1}" : "") + s) }
struct RegionDef { var id: String; var x: Double; var y: Double; var w: Double; var h: Double }
var regionDefs: [RegionDef] = []
func add(_ ink: Ink, _ d: @escaping (CGContext) -> Void) { items.append(Item(draw: d, ink: ink, glow: GLOW)) }
func call(_ n: Int, _ rule: String, _ x: Double, _ y: Double, _ note: String) { callouts.append(Callout(n: n, rule: rule, x: x, y: y, note: note)) }

@discardableResult
// A line too long for its place (maxw, mm): another language only. Latin takes Heros Cn Bold first, then any line is set
// narrower (to 85 %), then smaller (to 70 %): never cut (WORLD_TYPE.md §3).
func fitArgs(_ s: String, cap: Double, face: Face, track: Double, maxw: Double) -> (Double, Face, Double) {
  if LANG == "en" || maxw <= 0 { return (cap, face, 1) }
  var f = face
  if measure(s, cap: cap, face: f, track: track) > maxw && !CJK.contains(LANG) && f == .bold { f = .cond }
  let w = measure(s, cap: cap, face: f, track: track)
  if w <= maxw { return (cap, f, 1) }
  if w * 0.85 <= maxw { return (cap, f, maxw / w) }
  var c = max(cap * 0.7, cap * maxw / (w * 0.85))   // tracking does not scale with the cap: shrink again until it fits
  for _ in 0..<4 { let wc = measure(s, cap: c, face: f, track: track) * 0.85; if wc <= maxw || c <= cap * 0.7 { break }; c = max(cap * 0.7, c * maxw / wc) }
  return (c, f, 0.85) }
// One block, one face (WORLD_TYPE.md §3): the alarm items and the legend rows are each set in one face for the whole block
// and every sheet of the language, Heros Bold while each line fits, else Heros Cn Bold; the lines of one row share one
// width (narrower to 85 %, then one smaller size). Russian takes PT Sans Bold / Narrow Bold the same way; CJK has one face.
func blockFace(_ rows: [(String, Bool, Bool)], maxw: Double, cap: Double, track: Double) -> Face {   // (row, may take two lines, one line preferred)
  if LANG == "en" || CJK.contains(LANG) { return .bold }
  for (r, two, one) in rows {
    let ls = two ? breakLines(r, maxw: maxw, cap: cap, face: .bold, track: track, preferOne: one) : [r]
    if ls.contains(where: { measure($0, cap: cap, face: .bold, track: track) > maxw }) { return .cond } }
  return .bold }
func rowFit(_ lines: [String], cap: Double, face: Face, track: Double, maxw: Double) -> (Double, Double) {   // (cap, sx)
  func widest(_ c: Double) -> Double { lines.map { measure($0, cap: c, face: face, track: track) }.max() ?? 0 }
  let m = widest(cap)
  if m <= maxw { return (cap, 1) }   // English too since 12-09: its new line 3 is the first English row wider than its measure
  if m * 0.85 <= maxw { return (cap, maxw / m) }
  var c = max(cap * 0.7, cap * maxw / (m * 0.85))
  for _ in 0..<4 { let wc = widest(c) * 0.85; if wc <= maxw || c <= cap * 0.7 { break }; c = max(cap * 0.7, c * maxw / wc) }
  // A row the rule cannot fit (85 % width and 70 % of the size, its floor) is reported, never cut, and drawn as before (TR4,
  // 12-09; it found the legend's new half in fr, es and pt-BR on one line, which now takes two lines: arrowsHalf).
  if widest(c) * 0.85 > maxw + 0.01 { FileHandle.standardError.write(String(format: "FIT (%@): %@ is %.2f mm at the floor (cap %.2f mm, 85 %%) on %.0f mm\n", LANG, lines.map { T($0) }.joined(separator: " / "), widest(c) * 0.85, c, maxw).data(using: .utf8)!) }
  return (c, 0.85) }
// Two lines at most. CJK (not ko): wrap(). Else one line while it fits; a row English sets on one line (preferOne) stays
// on one line while 85 % width fits it. Two lines break at a space, in this order: at a phrase mark (after . , ; : or
// before "("), as the English rows break, the most even such break at full width, then at 85 % (rowFit narrows both
// lines alike); else the longest first line that leaves no word alone on a line (a parenthesis may) and no short word (2 letters, Korean
// one syllable: an article, a preposition, 그 이 한) hanging at its end; when no break fits, the one whose longer line is
// shortest (a phrase break if it costs at most 5 %). Never before a lone : ; ! ? » or after «.
func breakLines(_ s: String, maxw: Double, cap: Double, face: Face, track: Double, preferOne: Bool = false) -> [String] {
  if CJK.contains(LANG) && LANG != "ko" { return wrap(s, maxw: maxw, cap: cap, face: face, track: track) }
  TRANSLATED.insert(s)
  func w(_ x: String) -> Double { measureRaw(x, cap: cap, face: face, track: track) }
  let words = s.components(separatedBy: " ")
  if w(s) <= maxw || words.count < 2 || (preferOne && w(s) * 0.85 <= maxw) { return [s] }
  typealias Split = (a: String, b: String, m: Double, phrase: Bool, alone: Bool, hang: Bool)
  let splits: [Split] = (1..<words.count).filter { ![":", ";", "!", "?", "»"].contains(words[$0]) && words[$0 - 1] != "«" }.map { i in
    let a = words[..<i].joined(separator: " "), b = words[i...].joined(separator: " "), last = words[i - 1]
    let short = last.filter { $0.isLetter }.count <= (LANG == "ko" ? 1 : 2) && !".,;:".contains(last.last!)
    return (a, b, max(w(a), w(b)), ".,;:".contains(a.last!) || b.first == "(", (i == 1 || i == words.count - 1) && b.first != "(", short) }   // a parenthesis may stand alone
  if splits.isEmpty { return [s] }
  let fit = splits.filter { $0.m <= maxw }, best = splits.map { $0.m }.min()!
  let phrase = splits.filter { $0.phrase && !$0.alone }
  let pick = phrase.filter { $0.m <= maxw }.min(by: { $0.m < $1.m }) ?? phrase.filter { $0.m * 0.85 <= maxw }.min(by: { $0.m < $1.m })
    ?? fit.last(where: { !$0.alone && !$0.hang }) ?? fit.last(where: { !$0.alone }) ?? fit.last
    ?? splits.last(where: { $0.phrase && $0.m <= best * 1.05 }) ?? splits.first(where: { $0.m == best })!
  TRANSLATED.insert(pick.a); TRANSLATED.insert(pick.b)
  return [pick.a, pick.b] }
func text(_ s: String, _ x: Double, _ base: Double, cap: Double, face: Face = .bold, track: Double = 0.0, ink: Ink = .print, rot: Double = 0, align: Int = 0, sx: Double = 1, maxw: Double = 0) -> Double {
  if maxw > 0 && LANG != "en" { let (c, f, k) = fitArgs(s, cap: cap, face: face, track: track, maxw: maxw)
    if c != cap || f != face || k != 1 { return text(s, x, base, cap: c, face: f, track: track, ink: ink, rot: rot, align: align, sx: k, maxw: 0) } }
  let (d, r, faceName) = faceOf(face), s = T(s), track = CJK.contains(LANG) ? 0.0 : track
  var m = CGAffineTransform(scaleX: sx, y: 1)
  let f = sx == 1 ? CTFontCreateWithFontDescriptor(d, cap / r, nil) : CTFontCreateWithFontDescriptor(d, cap / r, &m)
  let line = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [NSAttributedString.Key(kCTFontAttributeName as String): f, NSAttributedString.Key(kCTKernAttributeName as String): track, NSAttributedString.Key("CTForegroundColorFromContext"): true]))
  let w = Double(CTLineGetTypographicBounds(line, nil, nil, nil)) - track
  let ox = align == 0 ? 0 : align == 1 ? -w / 2 : -w   // CTLine bounds already carry the font matrix (sx)
  add(ink) { c in c.saveGState(); c.translateBy(x: x, y: base); c.rotate(by: rot * .pi / 180); c.scaleBy(x: 1, y: -1); c.textPosition = CGPoint(x: ox, y: 0); CTLineDraw(line, c); c.restoreGState() }
  texts.append(TextRec(s: s, cap: cap, x: x + ox, base: base, w: w, face: faceName))
  return w }
// Width of a run without drawing it (same font path as text()).
func measureRaw(_ s: String, cap: Double, face: Face = .bold, track: Double = 0.0) -> Double {
  let (d, r, _) = faceOf(face), track = CJK.contains(LANG) ? 0.0 : track
  let f = CTFontCreateWithFontDescriptor(d, cap / r, nil)
  let line = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [NSAttributedString.Key(kCTFontAttributeName as String): f, NSAttributedString.Key(kCTKernAttributeName as String): track]))
  return Double(CTLineGetTypographicBounds(line, nil, nil, nil)) - track }
func measure(_ s: String, cap: Double, face: Face = .bold, track: Double = 0.0) -> Double {
  let (d, r, _) = faceOf(face), s = T(s), track = CJK.contains(LANG) ? 0.0 : track
  let f = CTFontCreateWithFontDescriptor(d, cap / r, nil)
  let line = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [NSAttributedString.Key(kCTFontAttributeName as String): f, NSAttributedString.Key(kCTKernAttributeName as String): track]))
  return Double(CTLineGetTypographicBounds(line, nil, nil, nil)) - track }
func rect(_ x: Double, _ y: Double, _ w: Double, _ h: Double, ink: Ink = .print) { add(ink) { c in c.fill(CGRect(x: x, y: y, width: w, height: h)) } }
func frameRect(_ x: Double, _ y: Double, _ w: Double, _ h: Double, _ lw: Double, ink: Ink = .print) { add(ink) { c in c.setLineWidth(lw); c.setLineDash(phase: 0, lengths: []); c.stroke(CGRect(x: x, y: y, width: w, height: h)) } }
func rrect(_ x: Double, _ y: Double, _ w: Double, _ h: Double, _ r: Double, lw: Double = 0, ink: Ink = .print) {
  add(ink) { c in let p = CGPath(roundedRect: CGRect(x: x, y: y, width: w, height: h), cornerWidth: r, cornerHeight: r, transform: nil); c.addPath(p); if lw > 0 { c.setLineWidth(lw); c.strokePath() } else { c.fillPath() } } }
func stroke(_ pts: [(Double, Double)], _ lw: Double, ink: Ink = .print, dash: [CGFloat]? = nil, close: Bool = false, round: Bool = false) {
  add(ink) { c in c.setLineWidth(lw); c.setLineCap(round ? .round : .butt); c.setLineJoin(round ? .round : .miter); c.setLineDash(phase: 0, lengths: dash ?? [])
    c.beginPath(); c.move(to: CGPoint(x: pts[0].0, y: pts[0].1)); for p in pts.dropFirst() { c.addLine(to: CGPoint(x: p.0, y: p.1)) }; if close { c.closePath() }; c.strokePath(); c.setLineDash(phase: 0, lengths: []) } }
func arc(_ cx: Double, _ cy: Double, _ r: Double, _ a0: Double, _ a1: Double, _ lw: Double, ink: Ink = .print, dash: [CGFloat]? = nil) {
  add(ink) { c in c.setLineWidth(lw); c.setLineCap(.butt); c.setLineDash(phase: 0, lengths: dash ?? []); c.beginPath(); c.addArc(center: CGPoint(x: cx, y: cy), radius: r, startAngle: a0 * .pi / 180, endAngle: a1 * .pi / 180, clockwise: false); c.strokePath(); c.setLineDash(phase: 0, lengths: []) } }
func dot(_ cx: Double, _ cy: Double, _ r: Double, ink: Ink = .print) { add(ink) { c in c.fillEllipse(in: CGRect(x: cx - r, y: cy - r, width: 2 * r, height: 2 * r)) } }
func ring(_ cx: Double, _ cy: Double, _ r: Double, _ lw: Double, ink: Ink = .print) { add(ink) { c in c.setLineWidth(lw); c.strokeEllipse(in: CGRect(x: cx - r, y: cy - r, width: 2 * r, height: 2 * r)) } }
func ellipse(_ cx: Double, _ cy: Double, _ rx: Double, _ ry: Double, rot: Double = 0, ink: Ink = .print) {
  add(ink) { c in c.saveGState(); c.translateBy(x: cx, y: cy); c.rotate(by: rot * .pi / 180); c.fillEllipse(in: CGRect(x: -rx, y: -ry, width: 2 * rx, height: 2 * ry)); c.restoreGState() } }
func poly(_ pts: [(Double, Double)], ink: Ink = .print) { add(ink) { c in c.beginPath(); c.move(to: CGPoint(x: pts[0].0, y: pts[0].1)); for p in pts.dropFirst() { c.addLine(to: CGPoint(x: p.0, y: p.1)) }; c.closePath(); c.fillPath() } }

// ---------------- pictograms (all sizes mm; stroke >= 0.6 mm, ISO 23601 §6 d; sign height >= 7 mm, §6 c)
// Arrowhead pointing along (dx, dy) with its tip at (x, y).
func head(_ x: Double, _ y: Double, _ dx: Double, _ dy: Double, len: Double = 4.2, half: Double = 2.6, ink: Ink = .red) {
  let l = (dx * dx + dy * dy).squareRoot(), ux = dx / l, uy = dy / l
  poly([(x, y), (x - ux * len - uy * half, y - uy * len + ux * half), (x - ux * len + uy * half, y - uy * len - ux * half)], ink: ink) }
// A route: red solid polyline with an arrowhead at the end (ISO 3864-3 arrow type D spirit, period line weight).
func route(_ pts: [(Double, Double)], lw: Double = 1.4, ink: Ink = .red, dash: [CGFloat]? = nil) {
  let n = pts.count, a = pts[n - 2], b = pts[n - 1], dx = b.0 - a.0, dy = b.1 - a.1, l = (dx * dx + dy * dy).squareRoot()
  var p = pts; p[n - 1] = (b.0 - dx / l * 3.6, b.1 - dy / l * 3.6)
  stroke(p, lw, ink: ink, dash: dash); head(b.0, b.1, dx, dy, ink: ink) }
// YOU ARE HERE: red dot with a printed ring.
func yah(_ x: Double, _ y: Double, r: Double = 3.4) { dot(x, y, r, ink: .red); ring(x, y, r + 1.9, 0.6, ink: .red) }
// Stair in plan (one flight, treads across, arrow DN along the run). Box (x, y, w, h), run downward.
func stairPlan(_ x: Double, _ y: Double, _ w: Double, _ h: Double, treads: Int = 9, dn: Bool = true, label: Bool = true) {
  frameRect(x, y, w, h, 0.6)
  for i in 1..<treads { let ty = y + h * Double(i) / Double(treads); stroke([(x, ty), (x + w, ty)], 0.35) }
  let cx = x + w / 2
  stroke([(cx, y + 2.2), (cx, y + h - 4.6)], 0.8); head(cx, y + h - 1.2, 0, 1, len: 3.6, half: 2.0, ink: .print)
  dot(cx, y + 2.2, 0.9)
  if label { text(dn ? "DN" : "UP", cx + 1.8, y + h * 0.42, cap: 2.8, face: .bold) } }
// Padlock in the HUD padlock's proportions (Lock_rect_*: body 39.3 x 20, shackle half-width 8.5, stroke 2.6), scaled to body width w.
func padlock(_ cx: Double, _ cy: Double, _ w: Double, ink: Ink = .print) {
  let k = w / 39.33, bh = 20.01 * k, top = cy - bh / 2 + 2.0 * k
  rrect(cx - w / 2, cy - bh / 2 + 2.0 * k, w, bh, 3.4 * k, ink: ink)
  let sw = 2.6 * k, hw = 8.5 * k, legTop = top - 4 * k
  add(ink) { c in c.setLineWidth(sw); c.setLineCap(.butt); c.beginPath(); c.move(to: CGPoint(x: cx - hw, y: top + 1 * k)); c.addLine(to: CGPoint(x: cx - hw, y: legTop)); c.addArc(center: CGPoint(x: cx, y: legTop), radius: hw, startAngle: .pi, endAngle: 0, clockwise: false); c.addLine(to: CGPoint(x: cx + hw, y: top + 1 * k)); c.strokePath() }
  // the insert (the crosshair point's place in the HUD lock) knocked out in paper
  add(.white) { c in c.fill(CGRect(x: cx - 1.0 * k * 3, y: cy - 0.2 * k * 3 + 2 * k, width: 2.0 * k * 3, height: 3.4 * k * 3)) } }
// Key B: key + split ring + tag (HUD direction B, Red 10-14), ink silhouette. Box width w, top-left (x, y).
func keyTag(_ x: Double, _ y: Double, _ w: Double, ink: Ink = .print) {
  let k = w / 30.0
  // tag (rect, rim + paper insert)
  rrect(x, y + 11 * k, 22 * k, 13 * k, 2.4 * k, ink: ink)
  rrect(x + 2.6 * k, y + 13.6 * k, 16.8 * k, 7.8 * k, 1.2 * k, ink: .white)
  // tag neck + ring
  rrect(x + 8.6 * k, y + 8.0 * k, 4.8 * k, 4.6 * k, 2.0 * k, ink: ink)
  arc(x + 11 * k, y + 5.6 * k, 4.6 * k, 120, 400, 1.0 * k, ink: ink)
  // key: bow with a hole, blade to the right with teeth
  rrect(x + 13.0 * k, y + 0.2 * k, 8.2 * k, 7.6 * k, 2.4 * k, ink: ink)
  dot(x + 15.4 * k, y + 4.0 * k, 1.1 * k, ink: .white)
  rect(x + 21.0 * k, y + 2.6 * k, 8.6 * k, 2.8 * k, ink: ink)
  poly([(x + 22.6 * k, y + 2.7 * k), (x + 23.6 * k, y + 1.4 * k), (x + 24.6 * k, y + 2.7 * k), (x + 25.6 * k, y + 1.4 * k), (x + 26.6 * k, y + 2.7 * k), (x + 27.6 * k, y + 1.4 * k), (x + 28.6 * k, y + 2.7 * k)], ink: ink) }
// 1990 console CRT TV, front view; optional sound arcs on the right (it is heard through walls).
func tv(_ x: Double, _ y: Double, _ w: Double, sound: Bool = true, ink: Ink = .print) {
  let h = w * 0.78
  rrect(x, y, w, h, w * 0.08, ink: ink)
  rrect(x + w * 0.08, y + h * 0.12, w * 0.62, h * 0.70, w * 0.09, ink: .white)
  dot(x + w * 0.84, y + h * 0.30, w * 0.055, ink: .white); dot(x + w * 0.84, y + h * 0.55, w * 0.055, ink: .white)
  rect(x + w * 0.12, y + h, w * 0.08, w * 0.06, ink: ink); rect(x + w * 0.80, y + h, w * 0.08, w * 0.06, ink: ink)
  if sound { for i in 0..<3 { arc(x + w * 0.98, y + h * 0.47, w * (0.20 + 0.15 * Double(i)), -38, 38, 0.6, ink: ink) } } }
// Ceiling troffer seen from below (2 x 4 lay-in), lamps dipping: short rays and a down tick.
func lampDip(_ x: Double, _ y: Double, _ w: Double, ink: Ink = .print) {
  let h = w * 0.42
  frameRect(x, y, w, h, 0.6, ink: ink)
  for i in 1...3 { let tx = x + w * Double(i) / 4; stroke([(tx, y + 1.0), (tx, y + h - 1.0)], 0.5, ink: ink) }
  rect(x + 0.3, y + h * 0.5, w - 0.6, h * 0.5 - 0.3, ink: .tint)        // the lower half dimmed
  for i in 0..<5 { let rx = x + w * (0.1 + 0.2 * Double(i)); stroke([(rx, y + h + 1.4), (rx, y + h + 3.4)], 0.6, ink: ink, dash: [0.9, 0.7]) } }
// Two shoe prints, walking upward (heard through the wall: shown behind a wall stub).
func steps(_ x: Double, _ y: Double, _ w: Double, ink: Ink = .print) {
  let k = w / 16.0
  func print1(_ px: Double, _ py: Double) { ellipse(px, py, 2.4 * k, 3.9 * k, rot: -8, ink: ink); ellipse(px + 0.6 * k, py + 6.2 * k, 1.9 * k, 2.1 * k, rot: -8, ink: ink) }
  print1(x + 4.0 * k, y + 5.0 * k); print1(x + 10.6 * k, y + 1.4 * k)
  rect(x + 14.6 * k, y - 0.6 * k, 1.2 * k, 14.2 * k, ink: ink) }
// Fire-alarm bell (period round gong, front view) with one strike.
func bell(_ x: Double, _ y: Double, _ w: Double, ink: Ink = .print) {
  let r = w * 0.36, cx = x + w / 2, cy = y + w / 2
  dot(cx, cy, r, ink: ink); ring(cx, cy, r * 0.42, 0.5, ink: .white); dot(cx, cy + r * 0.1, r * 0.16, ink: .white)
  arc(cx, cy, r + w * 0.10, -40, 40, 0.6, ink: ink); arc(cx, cy, r + w * 0.10, 140, 220, 0.6, ink: ink) }
// Plan door: wall gap of width dw on a horizontal wall at y, leaf hinged at (hx, y) swinging toward +y (dir 1) or -y.
func planDoor(_ hx: Double, _ y: Double, _ dw: Double, dir: Double = 1, right: Bool = true, ink: Ink = .print) {
  let sx = right ? 1.0 : -1.0
  stroke([(hx, y), (hx, y + dir * dw)], 0.5, ink: ink)
  let a0 = dir > 0 ? (right ? 0.0 : 90.0) : (right ? 270.0 : 180.0)
  arc(hx, y, dw, a0, a0 + 90, 0.3, ink: ink); _ = sx }
// Poché wall segments (horizontal / vertical), thickness t.
func wallH(_ x0: Double, _ x1: Double, _ y: Double, _ t: Double = 1.8) { rect(min(x0, x1), y - t / 2, abs(x1 - x0), t) }
func wallV(_ x: Double, _ y0: Double, _ y1: Double, _ t: Double = 1.8) { rect(x - t / 2, min(y0, y1), t, abs(y1 - y0)) }
// Numbered marker (printed ink disc, paper numeral) used on both the plan and the legend.
func marker(_ x: Double, _ y: Double, _ n: Int, r: Double = 3.6, ink: Ink = .print) { dot(x, y, r, ink: ink); text("\(n)", x, y + r * 0.52, cap: r * 1.05, face: .bold, ink: .white, align: 1) }

// ---------------- the common sheet (v2, 2026-10-22: 教程设计's contract, 10_proposal.md §5.2)
// Header + floor number, title block; no red footer: the red block is now the four numbered lines.
func sheet(level: String, tb: [String]) {
  frameRect(12, 12, W - 24, H - 24, 0.7)                                         // printed border
  // The header is one block: the title and the floor token share one face, fitted once for every floor of the language
  // (the longest token, B10+, deciding, with 10 mm at least between them), so it never changes from sheet to sheet.
  var hf = Face.bold, hc = 15.0, hk = 1.0
  if LANG != "en" {
    func longest(_ f: Face) -> Double { ["LEVEL 0", "LEVEL B9", "LEVEL B10+"].map { measure($0, cap: 15, face: f, track: 0.6) }.max()! }
    if !CJK.contains(LANG) && measure("EVACUATION PLAN", cap: 15, face: .bold, track: 0.6) > 392 - longest(.bold) - 10 { hf = .cond }
    (hc, _, hk) = fitArgs("EVACUATION PLAN", cap: 15, face: hf, track: 0.6, maxw: 392 - longest(hf) - 10) }
  text("EVACUATION PLAN", 20, 37, cap: hc, face: hf, track: 0.6, sx: hk)          // header, ISO §6 b: band >= 19.5, caps >= 11.7
  text(level, 412, 37, cap: 15, face: hf, track: 0.6, align: 2)                   // floor designation = the floor count (L9)
  stroke([(20, 44), (412, 44)], 0.6)
  tr("EVACUATION PLAN · " + level)
  var cx = 300.0; let ty = 243.0, th = 16.0, cap = tb[0].count > 8 ? 3.2 : 3.6, pad = 3.0   // LEVEL B10+ is two characters longer
  var cells: [(Double, Double)] = []
  for t in tb { let f = CTFontCreateWithFontDescriptor(faceOf(.bold).0, cap / capB, nil); let l = CTLineCreateWithAttributedString(NSAttributedString(string: T(t), attributes: [NSAttributedString.Key(kCTFontAttributeName as String): f, NSAttributedString.Key(kCTKernAttributeName as String): 0.15])); let w = Double(CTLineGetTypographicBounds(l, nil, nil, nil)) + 2 * pad; cells.append((cx, w)); cx += w }
  // A Latin or Cyrillic language: the three cells in one face at one width with the padding kept, Heros Bold while it
  // fits, else Heros Cn Bold, then narrower (to 85 %), then smaller (WORLD_TYPE.md §3). English and CJK as before.
  var tf = Face.bold, tc = cap, tk = 1.0
  if LANG != "en" && !CJK.contains(LANG) {
    func sum(_ f: Face, _ c: Double, _ ts: [String] = tb) -> Double { ts.map { measure($0, cap: c, face: f, track: 0.15) }.reduce(0, +) }
    // the face is decided by every floor's block (LEVEL 0, B9, and B10+ at its 3.2 mm), so the sheets of a language match
    let floors: [(String, Double)] = [("LEVEL 0", 3.6), ("LEVEL B9", 3.6), ("LEVEL B10+", 3.2)]
    if floors.contains(where: { sum(.bold, $0.1, [$0.0] + Array(tb.dropFirst())) + 6 * pad > 112 }) { tf = .cond }
    if sum(tf, cap) + 6 * pad > 112 { tk = max(0.85, (112 - 6 * pad) / sum(tf, cap))
      for _ in 0..<6 where sum(tf, tc) * tk + 6 * pad > 112 && tc > cap * 0.7 { tc = max(cap * 0.7, tc * (112 - 6 * pad) / (sum(tf, tc) * tk)) } }
    cx = 300.0; cells = []
    for t in tb { let w = measure(t, cap: tc, face: tf, track: 0.15) * tk + 2 * pad; cells.append((cx, w)); cx += w } }
  let scale = 112.0 / (cx - 300.0)
  var x = 300.0
  stroke([(300, ty), (412, ty), (412, ty + th), (300, ty + th)], 0.6, close: true)
  for (i, (_, w0)) in cells.enumerated() { let w = w0 * scale; if i > 0 { stroke([(x, ty), (x, ty + th)], 0.6) }
    if LANG != "en" && !CJK.contains(LANG) { text(tb[i], x + w / 2, ty + th / 2 + tc / 2, cap: tc, face: tf, track: 0.15, align: 1, sx: tk) }
    else { text(tb[i], x + w / 2, ty + th / 2 + cap / 2, cap: cap, track: 0.15, align: 1, maxw: w - 2) }; x += w } }
// The four lines (signed by 叙事 2026-10-22, research/narrative/40_floors_exit_tutorial_strings.md §3): white on safety red, x 20-288, y 214-259. Never RUN or HIDE as advice,
// nothing that says darkness hides you, never "relay" (RELAY §9.4; tutorial 10_proposal §5.2).
var LEVEL = "LEVEL 0"     // the floor on the header and the title block; CLI "level=B1" (C28: LEVEL 0, then B1, B2 …)
let WARDEN = "ON ALARM, A FLOOR WARDEN CHECKS EVERY ROOM."
// Line 3 (Red 2026-12-09; was IF THE LIGHTS DIM, / LEAVE THE AREA.): the sentence now says ALL and AT ONCE. zh-Hans as Red
// approved it; the other eight rows are in the tables as unsigned drafts. English keeps its break after the comma (AT ONCE
// at the head of the second line would read as "leave at once"); its first line is 115.6 mm on the 112 mm measure, so the
// row is set 96.9 % wide, as the row rule sets any long row.
let LINE3 = ["IF ALL THE LIGHTS DIM AT ONCE,", "LEAVE THE AREA."]
// Line 1 (TR4, Red 12-09 in 教程设计's chat, "改"; was WALK, DO NOT RUN.): only the slow walk is silent (A36). English breaks at
// the phrase mark after QUIETLY. (101.6 and 46.3 mm on the 112 mm measure, at full width), where breakLines breaks it for a
// language. zh-Hans as 教程设计 drafted it on Red's approval; the other eight rows are unsigned drafts in the tables.
let LINE1 = ["WALK SLOWLY AND QUIETLY.", "DO NOT RUN."]
// The legend's wall-arrow item (TR4, the same approval; was WALL ARROWS, / POINT THE WAY OUT): its halves at the signed comma,
// the head on one line, the second half on one or two (arrowsHalf). Its words come from the two LEGEND rows by key (legendWords()).
let ARROWS = ["WALL ARROWS", "POINT THE WAY WHEN THE LIGHTS DIM"]
var FITLOG = false        // CLI "fit": one stdout line for each alarm line (FIT) and legend line (LEG) as set; the art is the same
func alarmBlock(line4: [String] = ["STAIR DOORS ARE LOCKED.", "KEY AT SECURITY DESK."]) {
  rect(20, 208, 268, 51, ink: .red)
  text("IN CASE OF ALARM", 26, 216.4, cap: 4.4, track: 0.5, ink: .white)
  stroke([(26, 219.4), (282, 219.4)], 0.35, ink: .white)
  // Fine print (叙事 v1.1 §3, Red 2026-10-22 12:15 in the 叙事 chat): names a role only; not a numbered line.
  text(WARDEN, 282, 216.4, cap: 3.6, track: 0.2, ink: .white, align: 2, maxw: 256 - measure("IN CASE OF ALARM", cap: 4.4, track: 0.5) - 8)
  // Another language: the table's numbered row, its number dropped (the number is drawn apart), broken by breakLines;
  // the panel's one face is decided by the rows of every sheet (both line 4s), so the sheets of a language match.
  func one(_ n: Int, _ en: [String]) -> String { let row = T("\(n) " + en.joined(separator: " ")); return row.hasPrefix("\(n) ") ? String(row.dropFirst("\(n) ".count)) : row }
  let rows: [(Int, [String])] = [(1, LINE1), (2, ["CLOSE DOORS BEHIND YOU."]), (3, LINE3),
                                 (4, ["STAIR DOORS ARE LOCKED.", "KEY AT SECURITY DESK."]), (4, ["EXIT BY STAIR,", "ONE FLOOR DOWN."])]
  // One face for the block from all four rows (WORLD_TYPE.md §3), since TR4 (12-09) changed line 1: line 3's filter of the
  // same day is gone. Russian: line 3 (114.8 mm in PT Sans Bold) turns all four lines to PT Sans Narrow Bold (the holder's
  // call, 12-09). Every other language keeps its face. English keeps Heros Bold for the whole block (it has no condensed
  // step; the master's look) and fits a long row by the row rule (line 3 at 96.9 %).
  let face = LANG == "en" ? Face.bold : blockFace(rows.map { (one($0.0, $0.1), true, $0.1.count == 1) }, maxw: 112, cap: 5.0, track: 0.1)
  func item(_ n: Int, _ x: Double, _ base: Double, _ lines: [String]) {
    let (c, k) = rowFit(lines, cap: 5.0, face: face, track: 0.1, maxw: 112)
    text("\(n)", x, base, cap: c, face: face, track: 0, ink: .white)
    for (i, l) in lines.enumerated() { let w = text(l, x + 7, base + Double(i) * lp(7.6), cap: c, face: face, track: 0.1, ink: .white, sx: k)
      // fit: language, line, face, cap mm, width factor, natural width mm, width as set mm (measure 112), the words
      if FITLOG { print(String(format: "FIT\t%@\t%d\t%@\t%.3f\t%.4f\t%.2f\t%.2f\t%@", LANG, n, faceOf(face).2, c, k, measure(l, cap: c, face: face, track: 0.1), w, T(l))) } } }
  tr("IN CASE OF ALARM"); tr(WARDEN)
  for (n, l) in [(1, LINE1), (2, ["CLOSE DOORS BEHIND YOU."]), (3, LINE3), (4, line4)] { tr("\(n) " + l.joined(separator: " ")) }
  func L(_ n: Int, _ en: [String]) -> [String] { LANG == "en" ? en : breakLines(one(n, en), maxw: 112, cap: 5.0, face: face, track: 0.1, preferOne: en.count == 1) }
  item(1, 26, 228, L(1, LINE1))
  item(2, 26, 246, L(2, ["CLOSE DOORS BEHIND YOU."]))
  item(3, 156, 228, L(3, LINE3))
  item(4, 156, 246, L(4, line4))
  call(10, "L4", 33, 226, "walk: sprint steps are a 26 m noise")
  call(11, "L5", 33, 244, "shut doors add 9 m to its hearing path")
  call(12, "L6", 163, 226, "W1 lamps dip = it is near (live 10-22)")
  call(13, "L1 L2", 163, 244, "the stair door is locked; key at the station") }
// Desk with a console TV on it and a key tag on a hook: the security desk (player-facing name since 叙事 N1, 10-22; internally the station).
func station(_ x: Double, _ y: Double, _ w: Double, sound: Bool = false, ink: Ink = .print) {
  let k = w / 40.0
  tv(x + 3 * k, y, 16 * k, sound: false, ink: ink)                              // set on the desk, 12.5 k tall
  rect(x, y + 13.6 * k, 40 * k, 2.4 * k, ink: ink)                              // desk top
  rect(x + 1.5 * k, y + 16 * k, 2.2 * k, 9 * k, ink: ink)                       // leg
  rrect(x + 26 * k, y + 16 * k, 12.5 * k, 9 * k, 0.6 * k, ink: ink)             // pedestal
  stroke([(x + 27.5 * k, y + 20.5 * k), (x + 37 * k, y + 20.5 * k)], 0.35 * k, ink: .white)
  dot(x + 30 * k, y + 1.5 * k, 0.8 * k, ink: ink)                               // the hook
  keyTag(x + 23 * k, y + 1.0 * k, 14 * k, ink: ink)
  if sound { for i in 0..<3 { arc(x + 11 * k, y + 6 * k, (14 + 6 * Double(i)) * k, -70, -20, 0.45, ink: ink, dash: [1.4, 1.4]) } } }
// Stair enclosure in plan: walls, the stair door in the top wall SHUT with the padlock, the lit EXIT sign over it (C23), treads + DN.
func stairRoom(_ x: Double, _ y: Double, _ w: Double, _ h: Double, doorX: Double, exitLabel: Bool = true, lock: Bool = true) {
  let dw = 14.0
  if HALO_MM > 0 && GLOW { rect(x, y, w, h, ink: .phos) }                         // the stair glows as one block (the safe area)
  wallH(x, doorX - dw / 2, y); wallH(doorX + dw / 2, x + w, y); wallV(x, y, y + h); wallV(x + w, y, y + h); wallH(x, x + w, y + h)
  rect(doorX - dw / 2, y - 0.45, dw, 0.9)                                        // the leaf, shut
  stairPlan(x + 5, y + 7, w - 10, h - 11, treads: 8)
  if lock { padlock(doorX, y, 11) }
  if exitLabel { let room = x + w - 2.0 - (doorX + dw / 2 + 2), ew = measure("EXIT", cap: 5.0, track: 0.4)
    let key = "EXIT (over the stair door" + (lock ? ", padlocked)" : ")")
    if LANG == "en" {
      let esx = ew > room ? max(0.85, room / ew) : 1.0, ec = ew * esx > room ? max(3.6, 5.0 * room / (ew * esx)) : 5.0
      text("EXIT", doorX + dw / 2 + 2, y - 2.4, cap: ec, track: 0.4, ink: .red, sx: esx); tr(key, glow: GLOW)
    } else {
      func fitW() -> Double { let (c, f, k) = fitArgs("EXIT", cap: 5.0, face: .bold, track: 0.4, maxw: room); return measure("EXIT", cap: c, face: f, track: 0.4) * k }
      let full = T("EXIT"), savedExit = OVR["EXIT"], savedKey = OVR[key]
      var short: String? = nil
      if fitW() > room + 0.01, let s = EXIT_SHORT[LANG] { short = s; OVR["EXIT"] = s; OVR[key] = T(key).replacingOccurrences(of: full, with: s) }
      if fitW() > room + 0.01 { FileHandle.standardError.write(String(format: "FIT (%@): EXIT %.1f mm in %.1f mm\n", LANG, fitW(), room).data(using: .utf8)!) }
      text("EXIT", doorX + dw / 2 + 2, y - 2.4, cap: 5.0, track: 0.4, ink: .red, maxw: room); tr(key, glow: GLOW)
      if short != nil { OVR["EXIT"] = savedExit; OVR[key] = savedKey } } } }
// A stair-door word that will not fit even at Heros Cn Bold, 85 % and 70 %: its signed short form (the tables' note).
// Once a language needs it on one sheet, every sheet of that language prints it: one word for one door, and the TEXT
// panel's shared row says the same (de: 总控 11-03 20:4x on 平面视觉's recommendation; de.txt rows 66-67 follow).
// zh-Hans, zh-Hant, ja and ko: the sign itself says the short word since Red's EXIT C (11-04 08:06; 叙事 signed 出口 for
// zh-Hans 08:09 and zh-Hant 08:16, 出口 for ja and 출구 for ko 08:52, rows 66-67, 130-131 and 408 of each table), so every
// plan prints the sign's word.
let EXIT_SHORT = ["de": "AUSGANG", "zh-Hans": "出口", "zh-Hant": "出口", "ja": "出口", "ko": "출구"]
let EXIT_SHORT_EVERYWHERE: Set<String> = ["de", "zh-Hans", "zh-Hant", "ja", "ko"]
// Legend (right column x 300-412): the plan's own symbols. 3 rows (A, B); C adds the padlock.
// The wall-arrow swatch (R2, Red 10-29; 信息设计 + 叙事 signed 10-29): the wallpaper's turned motif at 1/25, one column
// of the K00 print cut from legend/flow.png (6 px/mm). Printed, never glowing; one printing for every platform.
let SWATCH: CGImage = {
  let u = URL(fileURLWithPath: "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D/Tools/print/ink/art_from_graphic/placard/legend/flow.png")
  let src = CGImageSourceCreateWithURL(u as CFURL, nil)!
  return CGImageSourceCreateImageAtIndex(src, 0, nil)!.cropping(to: CGRect(x: 90, y: 45, width: 90, height: 90))! }()
var PAINTMODE = "lit"
func swatch(_ x: Double, _ y: Double, _ w: Double, _ h: Double) {
  add(.print) { c in
    c.saveGState(); c.translateBy(x: x, y: y + h); c.scaleBy(x: 1, y: -1); c.interpolationQuality = .high
    c.draw(SWATCH, in: CGRect(x: 0, y: 0, width: w, height: h)); c.restoreGState()
    if PAINTMODE == "dark" { c.setFillColor(red: 0.035, green: 0.04, blue: 0.035, alpha: 0.88); c.fill(CGRect(x: x, y: y, width: w, height: h)) } }
  frameRect(x, y, w, h, 0.35) }
// A legend row of one or two lines (the wall-arrow item: up to three): the legend's one face, one width for its lines.
var LEGEND_FACE: Face? = nil
func legendFace() -> Face {
  // Decided by every row as it is set (WORLD_TYPE.md §3, one face per block): the wall-arrow item's second half as
  // arrowsHalf() sets it in the bold face (one line, or two where one line does not fit at 85 %), each line tested as any
  // other row's line. So a language keeps its bold face when the half's two lines fit (12-09: ru back to PT Sans Bold).
  if LEGEND_FACE == nil {
    let f = blockFace(["YOU ARE HERE", "STAIR (EXIT)", "ONE FLOOR DOWN", ARROWS[0], "BEYOND BREAK:", "NOT TO SCALE"].map { (T($0), false, false) } + [(T("SECURITY DESK (KEY)"), true, false)], maxw: 85, cap: 5.0, track: 0.1)
    LEGEND_FACE = f == .bold ? blockFace(arrowsHalf(.bold).map { ($0, false, false) }, maxw: 85, cap: 5.0, track: 0.1) : f }
  return LEGEND_FACE! }
// The wall-arrow item's second half (平面视觉's rule, 12-09): one line while it fits the 85 mm measure at the legend cap
// (5.0 mm) at 85 % width or more, as before; else two lines, so the item stands on three. The break: at the phrase boundary
// before the clause word (CLAUSE: WHEN, or its equivalent as the row is written: de BEI, ru ПРИ), unless a word would stand
// alone on a line; else by length, the longest first line that fits (else the most even), with no word alone on a line and
// no short word (two letters or less, Korean one syllable, or a clause word) at a line end. The item's lines then take the
// row rule together (one width, to 85 %, then one smaller size) at cap 5.0, and stand centred on the swatch (legend()).
let CLAUSE: [String: Set<String>] = ["en": ["WHEN"], "fr": ["QUAND"], "es": ["CUANDO"], "pt-BR": ["QUANDO"], "de": ["WENN", "BEI"], "ru": ["КОГДА", "ПРИ"]]
func arrowsHalf(_ face: Face) -> [String] {
  let s = T(ARROWS[1])
  if measure(s, cap: 5.0, face: face, track: 0.1) * 0.85 <= 85 { return [s] }
  if CJK.contains(LANG) && LANG != "ko" { return breakLines(s, maxw: 85, cap: 5.0, face: face, track: 0.1) }
  func w(_ x: String) -> Double { measureRaw(x, cap: 5.0, face: face, track: 0.1) }
  let ws = s.components(separatedBy: " "), n = ws.count, clause = CLAUSE[LANG] ?? []
  if n < 2 { return [s] }
  typealias Split = (a: String, b: String, m: Double, phrase: Bool, ok: Bool)
  let splits: [Split] = (1..<n).map { i in
    let a = ws[..<i].joined(separator: " "), b = ws[i...].joined(separator: " "), last = ws[i - 1]
    let short = last.filter { $0.isLetter }.count <= (LANG == "ko" ? 1 : 2) || clause.contains(last)
    return (a, b, max(w(a), w(b)), clause.contains(ws[i]), i > 1 && i < n - 1 && !short) }
  let ok = splits.filter { $0.ok }, phrase = ok.filter { $0.phrase }
  let pick = phrase.filter { $0.m <= 85 }.min(by: { $0.m < $1.m }) ?? phrase.filter { $0.m * 0.85 <= 85 }.min(by: { $0.m < $1.m })
    ?? ok.last(where: { $0.m <= 85 }) ?? ok.min(by: { $0.m < $1.m }) ?? splits.min(by: { $0.m < $1.m })!
  TRANSLATED.insert(pick.a); TRANSLATED.insert(pick.b)
  return [pick.a, pick.b] }
// English is fitted too since TR4 (12-09), in Heros Bold (it has no condensed step): POINT THE WAY WHEN THE LIGHTS DIM
// (136.8 mm at cap 5) is its first legend line wider than the 85 mm measure, and takes two lines at cap 5 (arrowsHalf).
// A row that still does not fit takes the row rule (one width, to 85 %, then one smaller size for all its lines).
func legendRow(_ lines: [String], _ x: Double, _ y: Double) {
  let ls = lines.map { T($0) }, f = legendFace(), (c, k) = rowFit(ls, cap: 5.0, face: f, track: 0.1, maxw: 85)
  for (i, l) in ls.enumerated() { let w = text(l, x, y + Double(i) * lp(7.6), cap: c, face: f, track: 0.1, sx: k)
    // fit: language, the row's first English line, face, cap mm, width factor, natural width mm, width as set mm (measure 85), the words
    if FITLOG { print(String(format: "LEG\t%@\t%@\t%@\t%.3f\t%.4f\t%.2f\t%.2f\t%@", LANG, lines[0], faceOf(f).2, c, k, measure(l, cap: c, face: f, track: 0.1), w, l)) } } }
// The legend's words (TR4, 12-09) are asked of the tables by the keys of the two LEGEND rows, the full sheet's (with the desk)
// and Phase 0's, never left to loadTable's derivation, which keeps whichever row Swift's per-process dictionary order meets
// first (the old rows, ... POINT THE WAY OUT, stay in the tables until the code asks for the new ones). Each " · " part after
// the first, and its halves at the signed comma (split as loadTable splits), set the words the legend draws: STAIR (EXIT),
// ONE FLOOR DOWN, SECURITY DESK (KEY), WALL ARROWS and the new half. LEGEND and YOU ARE HERE keep their own rows. A missing
// row is UNTRANSLATED; a row that splits otherwise than its key, or two rows that disagree on a word, go to stderr.
func legendKey(desk: Bool) -> String { "LEGEND: YOU ARE HERE · STAIR (EXIT), ONE FLOOR DOWN" + (desk ? " · SECURITY DESK (KEY)" : "") + " · " + ARROWS.joined(separator: ", ") }
func legendWords() {
  func warn(_ s: String) { FileHandle.standardError.write("LEGEND (\(LANG)): \(s)\n".data(using: .utf8)!) }
  var got: [String: String] = [:]
  for key in [legendKey(desk: true), legendKey(desk: false)] {
    guard let row = TABLE[key] else { MISSING.insert(key); continue }
    let ep = key.components(separatedBy: " · "), tp = row.components(separatedBy: " · ")
    if ep.count != tp.count { warn("the row has \(tp.count) parts, its key \(ep.count)"); continue }
    for (a, b) in zip(ep, tp).dropFirst() {
      let zs0 = b.contains("、") ? "、" : "，", zs = b.contains(zs0) ? zs0 : ", "
      let e2 = a.components(separatedBy: ", "), t2 = b.components(separatedBy: zs)
      var words = [(a, b)]
      if e2.count == 2 { if t2.count == 2 { words += [(e2[0], t2[0]), (e2[1], t2[1])] } else { warn("\(a) has no halves in \(b)") } }
      for (e, t) in words {
        if let g = got[e], g != t { warn("the two rows disagree on \(e): \(g) / \(t)") }
        got[e] = t; OVR[e] = t } } } }
func legend(lock: Bool, phase0: Bool = false, arrows: Bool = false, arrowsY: Double? = nil) {
  let lx = 300.0, tx = 326.0
  text("LEGEND", lx, 56, cap: 3.6, track: 0.4)
  tr("LEGEND: YOU ARE HERE · STAIR (EXIT), ONE FLOOR DOWN" + (phase0 ? "" : " · SECURITY DESK (KEY)") + (lock ? " · LOCKED DOOR" : "") + (arrows ? " · " + ARROWS.joined(separator: ", ") : ""))
  if arrows {                                                                     // the next free row: after the desk, or the stair in Phase 0
    let ty = arrowsY ?? (phase0 ? 125.0 : 154.0)
    swatch(lx + 2.5, ty - 6.3, 15, 15)
    // halves at the signed comma, from the LEGEND rows (legendWords); a second half on two lines (arrowsHalf) puts the item
    // on three lines, half a pitch higher, so they stand centred on the swatch as the two-line items stand on their symbols
    let half = arrowsHalf(legendFace())
    legendRow([ARROWS[0]] + half, 326, ty - Double(half.count - 1) * lp(7.6) / 2)
    call(5, "L9", lx + 10, ty, "the wall arrows point the way out; the lamps mean near") }
  stroke([(lx, 58.5), (412, 58.5)], 0.35)
  yah(lx + 10, 72); legendRow(["YOU ARE HERE"], tx, 74.5)
  stairPlan(lx + 4, 86, 12, 22, treads: 6, label: false); if !phase0 { padlock(lx + 10, 86, 8) }
  legendRow(["STAIR (EXIT)", "ONE FLOOR DOWN"], tx, 96)   // CJK: the halves of the signed LEGEND row
  if !phase0 { station(lx, 118, 22)
  if LANG == "en" { text("SECURITY", tx, 125, cap: 5.0, track: 0.1); text("DESK (KEY)", tx, 132.6, cap: 5.0, track: 0.1) }
  else { legendRow(breakLines(T("SECURITY DESK (KEY)"), maxw: 85, cap: 5.0, face: legendFace(), track: 0.1), tx, 125) } }   // one line: SECURITY alone is the desk lettering's word (W11)
  call(1, "L0", lx + 10, 72, "where you are")
  call(2, "L1 L9", lx + 10, 96, "the stair is the way on, one floor down")
  if !phase0 { call(3, "L2", lx + 11, 125, "the key is kept at the station (the playing TV)") }
  if lock {
    rect(lx + 9.55, 146, 0.9, 14); wallH(lx + 3, lx + 10, 146, 1.4); wallH(lx + 10, lx + 17, 160, 1.4); padlock(lx + 10, 153, 9)
    text("LOCKED DOOR", tx, 155.5, cap: 5.0, track: 0.1, maxw: 85)
    call(4, "L2", lx + 10, 153, "only doors a key opens") } }
// Plan notes in the right column (north points down: the plan is turned to the reader).
func notes(_ lines: [String], y: Double) {
  north(306, y + 6)
  for (i, l) in lines.enumerated() { text(l, 318, y + 4 + Double(i) * lp(5.5), cap: 2.8, face: .reg, track: 0.2, maxw: 93); tr(l) } }
// North arrow (the plan is aligned forward-up, so north points DOWN: the reader faces south, into the start room).
func north(_ x: Double, _ y: Double) {
  ring(x, y, 6, 0.35); poly([(x, y + 6), (x - 2.6, y - 2), (x, y), (x + 2.6, y - 2)]); text("N", x, y + 12.2, cap: 3.2, align: 1) }
// Drafting break on a route: two short slanted ticks (the distance here is not to scale).
func brk(_ x: Double, _ y: Double) { stroke([(x - 3.5, y + 1.2), (x + 3.5, y - 1.2)], 0.6); stroke([(x - 3.5, y + 3.2), (x + 3.5, y + 0.8)], 0.6) }

// ---------------- the start edge, true for every seed (FrontRoomsRoomStream: 2.4 m double door; placard at P1 west = the reader's right)
// Plan aligned to the reader (ISO 23601 §5 j, Levine 1982): up = the wall the placard hangs on = the start door.
func startEdge(doorX: Double, wallY: Double, x0: Double, x1: Double, s: Double) -> (Double, Double) {
  let dw = 2.4 * s, leaf = 1.12 * s
  wallH(x0, doorX - dw / 2, wallY); wallH(doorX + dw / 2, x1, wallY)
  rect(doorX - dw / 2, wallY - 0.45, leaf, 0.9); rect(doorX + dw / 2 - leaf, wallY - 0.45, leaf, 0.9)   // shut: it locked behind you
  stroke([(doorX, wallY - 1.6), (doorX, wallY + 1.6)], 0.35)
  text("NO REENTRY", doorX, wallY - 3.4, cap: 3.6, track: 0.3, align: 1, maxw: 90)                    // NYC LL5 1973 §C26-608.5 form (叙事 10-22)
  tr("NO REENTRY (the door into this floor)"); tr("YOU ARE HERE")
  let yx = doorX + 1.733 * s, yy = wallY + 1.1 * s
  let g = GLOW; GLOW = true; yah(yx, yy); GLOW = g
  text("YOU ARE HERE", yx + 7.5, yy + 1.9, cap: 5.0, track: 0.2, ink: .red, maxw: 282 - (yx + 7.5))
  call(20, "L0", yx, yy, "the dot is where the placard hangs")
  call(21, "L1", doorX, wallY - 3, "the door you came in by is shut: no way back")
  return (yx, yy) }

// =====================================================================================================
// OPTION A · ROUTE DIAGRAM: a typical floor, not to scale: YOU ARE HERE -> the station (key) -> the locked stair door -> down.
func buildA() {
  sheet(level: LEVEL, tb: [LEVEL, "SHEET A-2 OF 4", "PRINTED 11/89"])
  let x0 = 24.0, x1 = 284.0, top = 64.0, bot = 200.0
  let (yx, yy) = startEdge(doorX: 92, wallY: top, x0: x0, x1: x1, s: 10)
  wallV(x0, top, bot); wallV(x1, top, bot); wallH(x0, 220, bot)
  wallH(x0, 54, 100); wallH(70, 150, 100); wallH(190, x1, 100)                  // corridor wall: station door 54-70, arch 150-190
  wallV(110, 100, 140); wallV(110, 156, 170); wallH(x0, 110, 170)               // station room, east door 140-156
  text("SECURITY DESK", 28, 166, cap: 3.6, track: 0.3, maxw: 78); tr("SECURITY DESK")
  station(32, 110, 40, sound: true)
  call(22, "L2", 52, 125, "the key hangs at the station, where the TV plays")
  GLOW = true; stairRoom(220, 120, 64, 80, doorX: 250); GLOW = false
  text("STAIR A", 216, 196.5, cap: 3.6, track: 0.3, align: 2, maxw: 60); tr("STAIR A")
  call(23, "L1 L2 L9", 250, 160, "the EXIT: a locked stair door, one floor down")
  GLOW = true
  route([(yx, yy + 5.5), (yx, 84), (62, 84), (62, 118)])
  route([(80, 148), (200, 148), (200, 109), (250, 109), (250, 115.5)])
  GLOW = false
  legend(lock: false, arrows: true)
  notes(["TYPICAL FLOOR · NOT TO SCALE", "THIS FLOOR MAY DIFFER FROM PLAN"], y: 176)
  alarmBlock()
  tr(LEVEL + " · SHEET A-2 OF 4 · PRINTED 11/89")
  regionDefs = [RegionDef(id: "plan", x: 20, y: 46, w: 268, h: 158), RegionDef(id: "legend", x: 296, y: 46, w: 118, h: 158),
                RegionDef(id: "alarm", x: 20, y: 208, w: 268, h: 51), RegionDef(id: "titleblock", x: 296, y: 241, w: 118, h: 20)]
}

// =====================================================================================================
// OPTION B · TRUE PLAN: only what every seed guarantees (start wall, shut door, the dot, the 3 m cells), the route
// leaving across the match line, a drafting break, then the stair door at the far end.
func buildB() {
  sheet(level: "LEVEL 0", tb: ["LEVEL 0", "SHEET A-2 OF 4", "PRINTED 11/89"])
  let s = 10.0, doorX = 112.0, top = 76.0
  let x0 = doorX - 7.5 * s, x1 = doorX + 7.5 * s                                 // the 5-cell row MapRootFor guarantees (Standard L0)
  let grid = (0...5).map { x0 + Double($0) * 3 * s }
  for (i, gx) in grid.enumerated() { stroke([(gx, top - 12), (gx, top + 3 * s + 8)], 0.25, dash: [6, 2, 1, 2]); ring(gx, top - 16.5, 3.4, 0.35); text(["A", "B", "C", "D", "E", "F"][i], gx, top - 15.0, cap: 3.0, align: 1) }
  for (i, gy) in [top, top + 3 * s].enumerated() { stroke([(x0 - 8, gy), (x1 + 4, gy)], 0.25, dash: [6, 2, 1, 2]); ring(x0 - 12.5, gy, 3.4, 0.35); text(["1", "2"][i], x0 - 12.5, gy + 1.5, cap: 3.0, align: 1) }
  let (yx, yy) = startEdge(doorX: doorX, wallY: top, x0: x0 - 4, x1: x1 + 4, s: s)
  let ml = top + 3 * s + 12
  stroke([(x0 - 8, ml), (x1 + 4, ml)], 1.0, dash: [9, 2.5, 2, 2.5])
  text("MATCH LINE — SEE SHEET A-3", x0 - 8, ml + 6, cap: 3.0, track: 0.3)
  GLOW = true
  stroke([(yx, yy + 5.5), (yx, ml + 12)], 1.4, ink: .red)
  route([(yx, ml + 19), (yx, ml + 32.5)])
  stairRoom(yx - 22, ml + 38, 44, 42, doorX: yx)
  GLOW = false
  brk(yx, ml + 14.5)
  text("STAIR A", yx - 26, ml + 60, cap: 4.4, track: 0.3, align: 2)
  text("NOT TO SCALE", yx + 6, ml + 17.5, cap: 2.8, face: .reg, track: 0.2)
  call(24, "L1 L2 L9", yx, ml + 62, "the stair door, locked, at the far end of the route")
  legend(lock: false)
  notes(["SCALE: 1/8\" = 1'-0\"", "BEYOND MATCH LINE: NOT TO SCALE"], y: 176)
  alarmBlock()
}

// =====================================================================================================
// OPTION C · SEEDED SHEET: printed from this floor's map at its arrival door (illustration, not seed data).
func buildC() {
  sheet(level: "LEVEL B3", tb: ["LEVEL B3", "SHEET C-2 OF 4", "PRINTED 11/89"])
  let s = 8.4, gx0 = 30.0, gy0 = 66.0, cols = 7, rows = 5, cw = 3 * s
  for i in 0...cols { stroke([(gx0 + Double(i) * cw, gy0 - 4), (gx0 + Double(i) * cw, gy0 + Double(rows) * cw + 2)], 0.2, dash: [6, 2, 1, 2]) }
  for j in 0...rows { stroke([(gx0 - 4, gy0 + Double(j) * cw), (gx0 + Double(cols) * cw + 2, gy0 + Double(j) * cw)], 0.2, dash: [6, 2, 1, 2]) }
  let doorX = gx0 + 3.5 * cw
  let (yx, yy) = startEdge(doorX: doorX, wallY: gy0, x0: gx0, x1: gx0 + Double(cols) * cw, s: s)
  func eH(_ c: Int, _ r: Int, _ len: Int = 1) { wallH(gx0 + Double(c) * cw, gx0 + Double(c + len) * cw, gy0 + Double(r) * cw, 1.4) }
  func eV(_ c: Int, _ r: Int, _ len: Int = 1) { wallV(gx0 + Double(c) * cw, gy0 + Double(r) * cw, gy0 + Double(r + len) * cw, 1.4) }
  wallV(gx0, gy0, gy0 + Double(rows) * cw, 1.8); wallV(gx0 + Double(cols) * cw, gy0, gy0 + Double(rows) * cw, 1.8)
  eH(0, 2, 2); eH(4, 1, 2); eH(1, 4, 2); eH(5, 3, 2); eH(3, 3)
  eV(2, 0, 2); eV(5, 1, 2); eV(3, 2, 2); eV(1, 3); eV(6, 3, 2); eV(4, 4)
  let ldx = gx0 + 5 * cw, ldy = gy0 + 1.5 * cw
  rect(ldx - 1.0, ldy - 5.4, 2.0, 10.8, ink: .white); rect(ldx - 0.45, ldy - 5.4, 0.9, 10.8)
  padlock(ldx, ldy, 10)
  call(25, "L2", ldx, ldy, "a real locked door on this floor (not on Floor 1)")
  station(gx0 + 0.15 * cw, gy0 + 2.45 * cw, 26)
  call(26, "L2", gx0 + 0.6 * cw, gy0 + 2.7 * cw, "the station, drawn when it is inside the window")
  GLOW = true
  route([(yx, yy + 5.5), (yx, gy0 + 1.6 * cw), (gx0 + 6.5 * cw, gy0 + 1.6 * cw), (gx0 + 6.5 * cw, gy0 + Double(rows) * cw + 6)])
  text("STAIR A · EXIT", gx0 + 6.5 * cw - 3, gy0 + Double(rows) * cw + 9, cap: 5.0, track: 0.3, ink: .red, align: 2)
  GLOW = false
  call(27, "L1", gx0 + 6.5 * cw, gy0 + Double(rows) * cw + 4, "the bearing to the stair, set on arrival, never updates")
  legend(lock: true)
  notes(["SHEET C-3 BEYOND THIS EDGE", "PRINTED FOR LEVEL B3"], y: 176)
  alarmBlock()
}

// SHEET A · PHASE 0 (教程设计 10_proposal §5.5): ships before the stair locks. No station, no padlock; line 4 without the key.
func buildA0() {
  sheet(level: LEVEL, tb: [LEVEL, "SHEET A-2 OF 4", "PRINTED 11/89"])
  let x0 = 24.0, x1 = 284.0, top = 64.0, bot = 200.0
  let (yx, yy) = startEdge(doorX: 92, wallY: top, x0: x0, x1: x1, s: 10)
  wallV(x0, top, bot); wallV(x1, top, bot); wallH(x0, 220, bot)
  wallH(x0, 54, 100); wallH(70, 150, 100); wallH(190, x1, 100)
  wallV(110, 100, 140); wallV(110, 156, 170); wallH(x0, 110, 170)
  GLOW = true; stairRoom(220, 120, 64, 80, doorX: 250, lock: false); GLOW = false
  text("STAIR A", 216, 196.5, cap: 3.6, track: 0.3, align: 2, maxw: 60); tr("STAIR A")
  call(23, "L1 L9", 250, 160, "the EXIT: a stair door, one floor down")
  GLOW = true
  route([(yx, yy + 5.5), (yx, 84), (170, 84), (170, 109), (250, 109), (250, 115.5)])
  GLOW = false
  legend(lock: false, phase0: true, arrows: true)
  notes(["TYPICAL FLOOR · NOT TO SCALE", "THIS FLOOR MAY DIFFER FROM PLAN"], y: 176)
  alarmBlock(line4: ["EXIT BY STAIR,", "ONE FLOOR DOWN."])
  tr(LEVEL + " · SHEET A-2 OF 4 · PRINTED 11/89")
  regionDefs = [RegionDef(id: "plan", x: 20, y: 46, w: 268, h: 158), RegionDef(id: "legend", x: 296, y: 46, w: 118, h: 158),
                RegionDef(id: "alarm", x: 20, y: 208, w: 268, h: 51), RegionDef(id: "titleblock", x: 296, y: 241, w: 118, h: 20)]
}

// =====================================================================================================
// FLOOR 1 · THE FIRST ROOM (Red's option 1, 15:24; tutorial M2/M4, A26). The station is the first map room behind the
// start door. Plan-up = the wall the placard hangs on (ISO 23601 §5 j, Levine 1982). The room is drawn to one scale; the
// walk from its doorway to the EXIT (3-6 cells, a straight sight line) is broken and NOT TO SCALE.
// Geometry (geom=PATH.json): metres, room-local, x east, z north, origin = the SW corner of the wall centrelines;
// walls "N" "E" "S" "W"; "at" runs west to east on N/S and south to north on E/W. Without geom= the draft below is used.
var GEOM: [String: Any] = [:]
var DRAFT = false
let DRAFT_GEOM: [String: Any] = ["room_m": [9.0, 6.0], "mount": ["wall": "N", "at": 5.4], "start_door": ["wall": "S", "at": 3.0, "w": 2.4],
  "openings": [["id": "E1", "wall": "W", "at": 4.636, "w": 1.77, "exit": true], ["id": "E2", "wall": "S", "at": 7.29, "w": 1.29]],
  "desk": [6.16, 0.98, 6.92, 3.63]]                                              // W' rev 4 blockout + an assumed start door
// A CTM turn for a block of geometry (labels stay upright, outside it). glow: true so the pair runs in every pass.
func pushRot(_ cx: Double, _ cy: Double, _ deg: Double) {
  items.append(Item(draw: { c in c.saveGState(); c.translateBy(x: cx, y: cy); c.rotate(by: deg * .pi / 180); c.translateBy(x: -cx, y: -cy) }, ink: .print, glow: true)) }
func popRot() { items.append(Item(draw: { c in c.restoreGState() }, ink: .print, glow: true)) }
let SIDE: [String: (Double, Double)] = ["up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)]   // sheet, y down
let TURN: [String: Double] = ["up": 0, "right": 90, "down": 180, "left": -90]                               // stairRoom's frame -> face
func opposite(_ s: String) -> String { ["up": "down", "down": "up", "left": "right", "right": "left"][s]! }
// Stair enclosure whose door faces `face` (from the enclosure toward the walk). (dx, dy) = the door's centre on its wall
// line; w across the door wall, h deep. Drawn in stairRoom's frame and turned; the padlock stays upright.
func stairRoomFacing(_ dx: Double, _ dy: Double, face: String, w: Double, h: Double, lock: Bool) {
  let dw = 14.0, x = dx - w / 2, y = dy
  pushRot(dx, dy, TURN[face]!)
  if HALO_MM > 0 && GLOW { rect(x, y, w, h, ink: .phos) }
  wallH(x, dx - dw / 2, y); wallH(dx + dw / 2, x + w, y); wallV(x, y, y + h); wallV(x + w, y, y + h); wallH(x, x + w, y + h)
  rect(dx - dw / 2, y - 0.45, dw, 0.9)                                           // the leaf, shut
  stairPlan(x + 5, y + 7, w - 10, h - 11, treads: 8, label: false)
  popRot()
  if lock { padlock(dx, dy, 11) } }
// A shut double door (the start door, 2.4 m): two leaves in the wall gap and the meeting tick.
func doubleDoorShut(_ cx: Double, _ cy: Double, _ dw: Double, horiz: Bool) {
  let leaf = dw * 1.12 / 2.4
  if horiz { rect(cx - dw / 2, cy - 0.45, leaf, 0.9); rect(cx + dw / 2 - leaf, cy - 0.45, leaf, 0.9); stroke([(cx, cy - 1.6), (cx, cy + 1.6)], 0.35) }
  else { rect(cx - 0.45, cy - dw / 2, 0.9, leaf); rect(cx - 0.45, cy + dw / 2 - leaf, 0.9, leaf); stroke([(cx - 1.6, cy), (cx + 1.6, cy)], 0.35) } }
// North arrow pointing along (nx, ny) on the sheet (y down); "N" past the tip.
func northAt(_ x: Double, _ y: Double, _ nx: Double, _ ny: Double) {
  ring(x, y, 6, 0.35)
  pushRot(x, y, atan2(ny, nx) * 180 / .pi - 90); poly([(x, y + 6), (x - 2.6, y - 2), (x, y), (x + 2.6, y - 2)]); popRot()
  text("N", x + nx * 10.6, y + ny * 10.6 + 1.6, cap: 3.2, align: 1) }
func buildA1(phase0: Bool) {
  if GEOM.isEmpty { GEOM = DRAFT_GEOM; DRAFT = true }
  sheet(level: LEVEL, tb: [LEVEL, "SHEET A-2 OF 4", "PRINTED 11/89"])
  if DRAFT { text("DRAFT · ROOM GEOMETRY ASSUMED, NOT FROM SPEC 61", 24, 56, cap: 3.2, track: 0.3, ink: .tint) }
  let g = GEOM, room = g["room_m"] as! [Double]
  let mount = g["mount"] as! [String: Any], mwall = mount["wall"] as! String, mat = mount["at"] as! Double
  let NRM: [String: (Double, Double)] = ["N": (0, 1), "E": (1, 0), "S": (0, -1), "W": (-1, 0)]
  let F = NRM[mwall]!, R = (F.1, -F.0)                                           // the reader faces F; R is to their right
  func uv(_ p: (Double, Double)) -> (Double, Double) { (p.0 * R.0 + p.1 * R.1, p.0 * F.0 + p.1 * F.1) }
  func onWall(_ w: String, _ at: Double) -> (Double, Double) { w == "N" ? (at, room[1]) : w == "S" ? (at, 0) : w == "E" ? (room[0], at) : (0, at) }
  func side(_ w: String) -> String { let n = uv(NRM[w]!); return n.0 > 0.5 ? "right" : n.0 < -0.5 ? "left" : n.1 > 0.5 ? "up" : "down" }
  let cs = [(0.0, 0.0), (room[0], 0.0), (0.0, room[1]), (room[0], room[1])].map(uv)
  let umin = cs.map { $0.0 }.min()!, vmax = cs.map { $0.1 }.max()!
  let ru = cs.map { $0.0 }.max()! - umin, rv = vmax - cs.map { $0.1 }.min()!
  let ops = g["openings"] as! [[String: Any]]
  let exo = ops.first { ($0["exit"] as? Bool) == true }!
  let exWall = exo["wall"] as! String, exAt = exo["at"] as! Double
  let walk = side(exWall), d = SIDE[walk]!, horizWalk = walk == "left" || walk == "right"
  // scale: the room, the broken walk (Lw) and the enclosure (Sd deep, Sw across) fit the plan area x 28-280, y 52-196.
  // A vertical walk spends the short side of the sheet, so its walk and enclosure are drawn shorter.
  // (FD-b, 10-22: a 12 m deep room walking up got 5.3 mm/m, too small for YOU ARE HERE; the vertical walk, enclosure and
  // label reserve were cut to 20 / 30 / 10, which gives it about 7 mm/m. Horizontal walks are unchanged.)
  let Lw = horizWalk ? 58.0 : 20.0, Sd = horizWalk ? 52.0 : 30.0, Sw = 56.0, aw = 252.0, ah = 144.0
  let s = min(14.0, horizWalk ? min((aw - Lw - Sd - 4) / ru, (ah - 24) / rv) : min((ah - Lw - Sd - 10) / rv, (aw - 8) / ru))
  var ox = 0.0, oy = 0.0
  func P(_ p: (Double, Double)) -> (Double, Double) { let q = uv(p); return (ox + s * (q.0 - umin), oy + s * (vmax - q.1)) }
  // composition box (room + walk + enclosure + STAIR A beside a vertical one), centred; 8 mm kept under it for labels
  let e0 = P(onWall(exWall, exAt)), door0 = (e0.0 + d.0 * Lw, e0.1 + d.1 * Lw), far0 = (door0.0 + d.0 * Sd, door0.1 + d.1 * Sd)
  var bx0 = 0.0, by0 = 0.0, bx1 = s * ru, by1 = s * rv
  for p in [door0, far0] {
    let a = horizWalk ? (p.0, p.1 - Sw / 2) : (p.0 - Sw / 2, p.1), b = horizWalk ? (p.0, p.1 + Sw / 2) : (p.0 + Sw / 2 + (horizWalk ? 0 : 22), p.1)
    bx0 = min(bx0, a.0, b.0); by0 = min(by0, a.1, b.1); bx1 = max(bx1, a.0, b.0); by1 = max(by1, a.1, b.1) }
  ox = 28 + (aw - (bx1 - bx0)) / 2 - bx0; oy = 52 + (ah - 8 - (by1 - by0)) / 2 - by0
  let rL = ox, rT = oy, rR = ox + s * ru, rB = oy + s * rv
  struct Box { var x0: Double; var y0: Double; var x1: Double; var y1: Double }
  func segHits(_ b: Box, _ p: (Double, Double), _ q: (Double, Double), pad: Double = 2.0) -> Bool {
    !(max(p.0, q.0) + pad < b.x0 || min(p.0, q.0) - pad > b.x1 || max(p.1, q.1) + pad < b.y0 || min(p.1, q.1) - pad > b.y1) }
  func overlap(_ a: Box, _ b: Box) -> Bool { !(a.x1 < b.x0 || a.x0 > b.x1 || a.y1 < b.y0 || a.y0 > b.y1) }
  func inside(_ a: Box) -> Bool { a.x0 > rL + 2 && a.x1 < rR - 2 && a.y0 > rT + 2 && a.y1 < rB - 2 }
  // the room's walls, with the openings and the start door as gaps
  let sd = g["start_door"] as! [String: Any], sdWall = sd["wall"] as! String, sdAt = sd["at"] as! Double, sdW = (sd["w"] as? Double) ?? 2.4
  var gaps: [String: [(Double, Double)]] = [:]
  for o in ops { let at = o["at"] as! Double, w = o["w"] as! Double; gaps[o["wall"] as! String, default: []].append((at - w / 2, at + w / 2)) }
  gaps[sdWall, default: []].append((sdAt - sdW / 2, sdAt + sdW / 2))
  for w in ["N", "E", "S", "W"] {
    let len = (w == "N" || w == "S") ? room[0] : room[1]
    var a = 0.0, segs: [(Double, Double)] = []
    for gp in (gaps[w] ?? []).sorted(by: { $0.0 < $1.0 }) { segs.append((a, gp.0)); a = gp.1 }
    segs.append((a, len))
    for sg in segs where sg.1 > sg.0 {
      let p0 = P(onWall(w, sg.0)), p1 = P(onWall(w, sg.1))
      if abs(p0.1 - p1.1) < 0.01 { wallH(p0.0, p1.0, p0.1) } else { wallV(p0.0, p0.1, p1.1) } } }
  for (cx, cy) in [(rL, rT), (rR, rT), (rL, rB), (rR, rB)] { rect(cx - 0.9, cy - 0.9, 1.8, 1.8) }     // close the corners
  // Solid shells inside the room ("solids": [[x0, z0, x1, z1]]; FD-b's NE pier, a pipe shaft the map builds as architecture),
  // in poché like the walls. Nothing is placed on them.
  var solids: [Box] = []
  for r in (g["solids"] as? [[Double]]) ?? [] {
    let a = P((r[0], r[1])), b = P((r[2], r[3]))
    let bx = Box(x0: min(a.0, b.0), y0: min(a.1, b.1), x1: max(a.0, b.0), y1: max(a.1, b.1))
    rect(bx.x0, bx.y0, bx.x1 - bx.x0, bx.y1 - bx.y0); solids.append(bx) }
  // Placement, in order: the walk (clear of the real desk), NO REENTRY (fixed, outside the start door), YOU ARE HERE
  // (clear of the walk), then the desk symbol and its name (clear of all of these; it is a symbol, so it may slide off
  // the desk's footprint a little).
  let mp = P(onWall(mwall, mat)), yx = mp.0, yy = mp.1 + 9.0
  let dk = g["desk"] as! [Double], dA = P((dk[0], dk[1])), dB = P((dk[2], dk[3]))
  let deskFoot = Box(x0: min(dA.0, dB.0), y0: min(dA.1, dB.1), x1: max(dA.0, dB.0), y1: max(dA.1, dB.1)), dc = ((dA.0 + dB.0) / 2, (dA.1 + dB.1) / 2)
  frameRect(deskFoot.x0, deskFoot.y0, deskFoot.x1 - deskFoot.x0, deskFoot.y1 - deskFoot.y0, 0.35)   // the counter, as built (plan furniture line)
  let ex = P(onWall(exWall, exAt)), door = (ex.0 + d.0 * Lw, ex.1 + d.1 * Lw), face = opposite(walk)
  let tip = (door.0 - d.0 * 6.0, door.1 - d.1 * 6.0), A = (ex.0 - d.0 * 8, ex.1 - d.1 * 8)   // A: on the doorway's axis, inside
  let sx = A.0 >= yx ? 1.0 : -1.0
  var cands: [[(Double, Double)]] = []
  if horizWalk {
    cands.append([(yx, yy + 5.5), (yx, ex.1), tip])                                // down from the dot, then out
    cands.append([(yx + sx * 5.5, yy), (A.0, yy), (A.0, ex.1), tip]) }             // across first, then down the axis
  else if walk == "up" { cands.append([(yx + sx * 5.5, yy), (ex.0, yy), tip]) }
  else { for f in [0.5, 0.25, 0.75, 0.9] { let jy = yy + 5.5 + f * (A.1 - yy - 5.5); cands.append([(yx, yy + 5.5), (yx, jy), (ex.0, jy), tip]) } }
  func clear(_ c: [(Double, Double)], _ b: Box, _ pad: Double) -> Bool { !zip(c, c.dropFirst()).contains { segHits(b, $0.0, $0.1, pad: pad) } }
  let walkPts = cands.first { c in clear(c, deskFoot, 1.5) && solids.allSatisfy { clear(c, $0, 1.5) } } ?? cands[0]
  GLOW = true; yah(yx, yy); route(walkPts); GLOW = false
  // the start door, shut behind you; its label outside
  let sdp = P(onWall(sdWall, sdAt)), sdSide = side(sdWall), nrw = measure("NO REENTRY", cap: 3.6, track: 0.3)
  doubleDoorShut(sdp.0, sdp.1, s * sdW, horiz: sdSide == "up" || sdSide == "down")
  var nrBox: Box
  switch sdSide {
  case "down": text("NO REENTRY", sdp.0, sdp.1 + 7.0, cap: 3.6, track: 0.3, align: 1, maxw: 70); nrBox = Box(x0: sdp.0 - nrw / 2, y0: sdp.1 + 3.4, x1: sdp.0 + nrw / 2, y1: sdp.1 + 7.0)
  case "up": text("NO REENTRY", sdp.0, sdp.1 - 3.4, cap: 3.6, track: 0.3, align: 1, maxw: 70); nrBox = Box(x0: sdp.0 - nrw / 2, y0: sdp.1 - 7.0, x1: sdp.0 + nrw / 2, y1: sdp.1 - 3.4)
  case "left": text("NO REENTRY", sdp.0 - 3.4, sdp.1 + 1.8, cap: 3.6, track: 0.3, align: 2, maxw: 70); nrBox = Box(x0: sdp.0 - 3.4 - nrw, y0: sdp.1 - 1.8, x1: sdp.0 - 3.4, y1: sdp.1 + 1.8)
  default: text("NO REENTRY", sdp.0 + 3.4, sdp.1 + 1.8, cap: 3.6, track: 0.3, maxw: 70); nrBox = Box(x0: sdp.0 + 3.4, y0: sdp.1 - 1.8, x1: sdp.0 + 3.4 + nrw, y1: sdp.1 + 1.8) }
  // YOU ARE HERE: beside the dot, else under the walk; one line, else two (YOU ARE / HERE); clear of the walk, in the room
  let yl1 = measure("YOU ARE HERE", cap: 5.0, track: 0.2), yl2 = measure("YOU ARE", cap: 5.0, track: 0.2)
  var ycands: [(Double, Double, Int, Bool)] = []                                 // x, first baseline, align, two lines
  for two in [false, true] {                                                      // beside the dot, centred under it, then below
    ycands.append((yx + 7.5, yy + 1.9, 0, two)); ycands.append((yx - 7.5, yy + 1.9, 2, two)); ycands.append((yx, yy + 12.0, 1, two))
    for dy in [10.5, 15.5] { ycands.append((yx + 7.5, yy + dy, 0, two)); ycands.append((yx - 7.5, yy + dy, 2, two)) } }
  func ybox(_ c: (Double, Double, Int, Bool)) -> Box {
    let w = c.3 ? yl2 : yl1, x0 = c.2 == 0 ? c.0 : c.2 == 1 ? c.0 - w / 2 : c.0 - w
    return Box(x0: x0, y0: c.1 - 5.0, x1: x0 + w, y1: c.1 + (c.3 ? 7.6 : 0)) }
  let yc = ycands.first { c in let b = ybox(c); return inside(b) && clear(walkPts, b, 1.2) && !overlap(b, Box(x0: yx - 5.4, y0: yy - 5.4, x1: yx + 5.4, y1: yy + 5.4)) && !solids.contains { overlap($0, b) } && !overlap(b, deskFoot) } ?? ycands[0]
  if yc.3 && LANG != "en" { let s = T("YOU ARE HERE"), f = blockFace([(s, true, false)], maxw: 70, cap: 5.0, track: 0.2), ls = breakLines(s, maxw: 70, cap: 5.0, face: f, track: 0.2), (c, k) = rowFit(ls, cap: 5.0, face: f, track: 0.2, maxw: 70)
    for (i, l) in ls.enumerated() { text(l, yc.0, yc.1 + Double(i) * lp(7.6), cap: c, face: f, track: 0.2, ink: .red, align: yc.2, sx: k) } }
  else if yc.3 { text("YOU ARE", yc.0, yc.1, cap: 5.0, track: 0.2, ink: .red, align: yc.2); text("HERE", yc.0, yc.1 + 7.6, cap: 5.0, track: 0.2, ink: .red, align: yc.2) }
  else { text("YOU ARE HERE", yc.0, yc.1, cap: 5.0, track: 0.2, ink: .red, align: yc.2) }
  tr("YOU ARE HERE")
  call(20, "L0", yx, yy, "the dot is the placard, by the desk")
  // the desk symbol (desk, playing set, key; Phase 0: the name only), slid off the footprint only as far as it must
  let pw = min(30.0, 0.3 * s * ru), k = pw / 40, ph = 25 * k, sdw = measure("SECURITY DESK", cap: 3.6, track: 0.3)
  let taken = [ybox(yc), nrBox, Box(x0: yx - 5.4, y0: yy - 5.4, x1: yx + 5.4, y1: yy + 5.4), deskFoot] + solids   // beside the counter, not on it
  func dbox(_ x: Double, _ y: Double) -> Box {                                   // symbol at (x, y) top-left + its name below
    phase0 ? Box(x0: x + pw / 2 - sdw / 2, y0: y + ph / 2 - 2.0, x1: x + pw / 2 + sdw / 2, y1: y + ph / 2 + 2.0)
           : Box(x0: min(x, x + pw / 2 - sdw / 2), y0: y - 18.4 * k, x1: max(x + 36 * k, x + pw / 2 + sdw / 2), y1: y + ph + 5.6) }
  var best: (Double, Double)? = nil
  search: for r in stride(from: 0.0, through: 40.0, by: 4.0) {
    for (ux, uy) in [(0.0, 0.0), (0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, 1), (1, -1), (-1, -1)] where r > 0 || (ux == 0 && uy == 0) {
      let x = dc.0 - pw / 2 + ux * r, y = dc.1 - ph / 2 + uy * r, b = dbox(x, y)
      if inside(b) && clear(walkPts, b, 1.2) && !taken.contains(where: { overlap($0, b) }) { best = (x, y); break search } } }
  if best == nil {                                                                // a finer, nearest-first search (FD-b 4 x 3: the counter mid-room)
    var offs: [(Double, Double)] = []
    for i in -25...25 { for j in -25...25 { offs.append((Double(i) * 2, Double(j) * 2)) } }
    offs.sort { $0.0 * $0.0 + $0.1 * $0.1 < $1.0 * $1.0 + $1.1 * $1.1 }
    for (ox2, oy2) in offs {
      let x = dc.0 - pw / 2 + ox2, y = dc.1 - ph / 2 + oy2, b = dbox(x, y)
      if inside(b) && clear(walkPts, b, 1.2) && !taken.contains(where: { overlap($0, b) }) { best = (x, y); break } } }
  let (px, py) = best ?? (dc.0 - pw / 2, dc.1 - ph / 2)
  if !phase0 { station(px, py, pw, sound: true); call(22, "L2", px + pw / 2, py + ph / 2, "the key hangs here, where the TV plays") }
  text("SECURITY DESK", px + pw / 2, phase0 ? py + ph / 2 + 1.8 : py + ph + 5.4, cap: 3.6, track: 0.3, align: 1, maxw: max(40, pw - 4)); tr("SECURITY DESK")
  tr("NO REENTRY (the door into this floor)")
  call(21, "L1", sdp.0, sdp.1, "the door you came in by is shut: no way back")
  // the stair enclosure at the end of the walk, its door facing the room
  GLOW = true
  stairRoomFacing(door.0, door.1, face: face, w: Sw, h: Sd, lock: !phase0)
  let sc = (door.0 + d.0 * Sd / 2, door.1 + d.1 * Sd / 2)
  switch face {
  case "right": text("EXIT", door.0 + 2.0, door.1 - 7.0 - 2.4, cap: 5.0, track: 0.4, ink: .red, maxw: 48)
  case "left": text("EXIT", door.0 - 2.0, door.1 - 7.0 - 2.4, cap: 5.0, track: 0.4, ink: .red, align: 2, maxw: 48)
  case "down": text("EXIT", door.0 + 9.0, door.1 + 2.4 + 5.0, cap: 5.0, track: 0.4, ink: .red, maxw: 48)
  default: text("EXIT", door.0 + 9.0, door.1 - 2.4, cap: 5.0, track: 0.4, ink: .red, maxw: 48) }
  tr("EXIT (over the stair door" + (phase0 ? ")" : ", padlocked)"), glow: true)
  GLOW = false
  text("DN", sc.0 + (horizWalk ? 0 : 1.8), sc.1 + (horizWalk ? -1.6 : 1.4), cap: 2.8, align: horizWalk ? 1 : 0)
  if horizWalk { text("STAIR A", sc.0, sc.1 + Sw / 2 + 6.0, cap: 3.6, track: 0.3, align: 1, maxw: 60) }
  else { text("STAIR A", sc.0 + Sw / 2 + 3.0, sc.1 + 1.8, cap: 3.6, track: 0.3, maxw: 60) }
  tr("STAIR A")
  call(23, phase0 ? "L1 L9" : "L1 L2 L9", sc.0, sc.1, "the EXIT, in sight from the doorway: a stair door, one floor down")
  // a drafting break on the walk (3-6 cells, not to scale)
  let mx = (ex.0 + door.0) / 2, my = (ex.1 + door.1) / 2
  GLOW = true
  if horizWalk { rect(mx - 1.3, my - 1.6, 2.6, 3.2, ink: .white) } else { rect(mx - 1.6, my - 1.3, 3.2, 2.6, ink: .white) }
  GLOW = false
  pushRot(mx, my, horizWalk ? 90 : 0); brk(mx, my - 2.2); popRot()
  // the room sheet's rows: BEYOND BREAK takes the stair's/desk's next slot, so WALL ARROWS goes one row lower; on the
  // full sheet that pushes the north arrow and its note into the free band above the title block (10-29).
  legend(lock: false, phase0: phase0, arrows: true, arrowsY: phase0 ? 154 : 183)
  let nn = uv((0, 1))
  let northY = 216.0                                                             // same place on both Floor 1 sheets
  northAt(306, northY, nn.0, -nn.1)
  // The room is drawn to one scale; only the walk past the break is not. A legend row keyed by the plan's own break
  // mark, so the words never read as "break glass" (叙事 40 §9). Next free row: after the stair (Phase 0) or the desk.
  let by = phase0 ? 125.0 : 154.0, gy = by + 1.3, gx = 310.0
  route([(301, gy), (319, gy)])
  rect(gx - 1.3, gy - 1.6, 2.6, 3.2, ink: .white)
  pushRot(gx, gy, 90); brk(gx, gy - 2.2); popRot()
  legendRow(["BEYOND BREAK:", "NOT TO SCALE"], 326, by)
  tr("BEYOND BREAK: NOT TO SCALE")
  text("THIS FLOOR MAY DIFFER FROM PLAN", 318, northY + 1.4, cap: 2.8, face: .reg, track: 0.2, maxw: 93); tr("THIS FLOOR MAY DIFFER FROM PLAN")
  if phase0 { alarmBlock(line4: ["EXIT BY STAIR,", "ONE FLOOR DOWN."]) } else { alarmBlock() }
  tr(LEVEL + " · SHEET A-2 OF 4 · PRINTED 11/89")
  regionDefs = [RegionDef(id: "plan", x: 20, y: 46, w: 268, h: 158), RegionDef(id: "legend", x: 296, y: 46, w: 118, h: 178),
                RegionDef(id: "alarm", x: 20, y: 208, w: 268, h: 51), RegionDef(id: "titleblock", x: 296, y: 241, w: 118, h: 20)]
}

// ---------------- render
// Phosphor underprint (2026-10-22, 游戏视觉's dark check VL386): the glowing marks are dark ink (red, black), and dark ink
// over a glow only climbs back to the paper (A4 0.92 against the 1.30 bar). As on a real photoluminescent plan, the
// pigment is the pale ground: a band of phosphor ink (v3's legend ink #D6DEBD) within HALO_MM of every glowing mark is
// printed first, the other inks overprint it, and the glow mask is where that ink stays visible. In the dark the marks
// read dark on a glowing band. HALO_MM 0 = the pre-halo sheets (glow mask = the marks).
var HALO_MM = 1.5
// Band ink rev 2 (21:0x, 游戏视觉's in-game run at 21:03): #DDE5C3, 5 % lighter than v3's #D6DEBD, so the dead-area case at the
// dimmer start spot (85, 2) clears 1.30 (1.266 with #D6DEBD; about 1.32 predicted). CLI phos=0.839,0.871,0.741 reproduces rev 1.
let PAPER: (Double, Double, Double) = (0.957, 0.945, 0.91)
var PHOS: (Double, Double, Double) = (221.0 / 255, 229.0 / 255, 195.0 / 255)
var MODE = "lit"
func context(_ pw: Int, _ ph: Int, _ pxPerMM: Double) -> CGContext {
  let c = CGContext(data: nil, width: pw, height: ph, bitsPerComponent: 8, bytesPerRow: pw * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
  c.interpolationQuality = .high; c.setShouldAntialias(true); c.setAllowsFontSmoothing(false)
  c.translateBy(x: 0, y: CGFloat(ph)); c.scaleBy(x: pxPerMM * Double(pw) / (W * pxPerMM), y: -pxPerMM * Double(ph) / (H * pxPerMM))
  return c }
func paint(_ c: CGContext, mode: String) {
  PAINTMODE = mode
  let paper: (CGFloat, CGFloat, CGFloat) = mode == "dark" ? (0.035, 0.04, 0.035) : mode == "glow" ? (0, 0, 0) : (0.957, 0.945, 0.91)
  c.setFillColor(red: paper.0, green: paper.1, blue: paper.2, alpha: 1); c.fill(CGRect(x: 0, y: 0, width: W, height: H))
  for it in items {
    var col: (CGFloat, CGFloat, CGFloat)
    if mode == "glow" { if !it.glow { continue }; col = it.ink == .white ? (0, 0, 0) : (1, 1, 1) }
    else if mode == "dark" {
      if it.glow && it.ink != .white && HALO_MM == 0 { col = (0.78, 0.97, 0.69) }
      else { switch it.ink { case .white, .phos: col = paper; case .red: col = (0.20, 0.05, 0.05); default: col = (0.10, 0.11, 0.10) } } }
    else { switch it.ink { case .white, .phos: col = (0.957, 0.945, 0.91); case .red: col = (0.78, 0.06, 0.18); case .tint: col = (0.62, 0.61, 0.58); default: col = (0.09, 0.09, 0.09) } }
    c.setFillColor(red: col.0, green: col.1, blue: col.2, alpha: 1); c.setStrokeColor(red: col.0, green: col.1, blue: col.2, alpha: 1)
    it.draw(c) } }
func bytes(_ c: CGContext) -> UnsafeMutablePointer<UInt8> { c.data!.assumingMemoryBound(to: UInt8.self) }
// The band: coverage 1 within r px of a glowing mark, an anti-aliased edge one pixel wide (brute-force distance to each seed).
func band(_ m: UnsafeMutablePointer<UInt8>, _ pw: Int, _ ph: Int, _ r: Double) -> [Float] {
  let R = Int(r.rounded(.up)) + 1
  var dist = [Float](repeating: .infinity, count: pw * ph)
  var offs: [(Int, Int, Float)] = []
  for dy in -R...R { for dx in -R...R { let d = Float((Double(dx * dx + dy * dy)).squareRoot()); if Double(d) <= Double(R) { offs.append((dx, dy, d)) } } }
  for y in 0..<ph { for x in 0..<pw where m[(y * pw + x) * 4] > 127 {
    for (dx, dy, d) in offs { let X = x + dx, Y = y + dy; if X < 0 || Y < 0 || X >= pw || Y >= ph { continue }; let i = Y * pw + X; if d < dist[i] { dist[i] = d } } } }
  return dist.map { max(0, min(1, Float(r) + 0.5 - $0)) } }
func lum(_ r: Double, _ g: Double, _ b: Double) -> Double { 0.2126 * r + 0.7152 * g + 0.0722 * b }
func render(_ path: String, pxPerMM: Double, mode: String) {
  MODE = mode
  let pw = Int((W * pxPerMM).rounded()), ph = Int((H * pxPerMM).rounded())
  let c = context(pw, ph, pxPerMM)
  if HALO_MM > 0 {
    let mc = context(pw, ph, pxPerMM); paint(mc, mode: "glow")
    let h = band(bytes(mc), pw, ph, HALO_MM * pxPerMM)
    let lc = context(pw, ph, pxPerMM); paint(lc, mode: "lit"); let L = bytes(lc)
    paint(c, mode: mode == "glow" ? "lit" : mode); let O = bytes(c)
    let k = (PHOS.0 / PAPER.0, PHOS.1 / PAPER.1, PHOS.2 / PAPER.2), lp = lum(PHOS.0, PHOS.1, PHOS.2)
    for i in 0..<(pw * ph) where h[i] > 0 {
      let a = Double(h[i]), o = i * 4
      // the lit sheet with the underprint (multiplied under every ink), and how much phosphor stays visible there
      let r = Double(L[o]) / 255 * (1 - a + a * k.0), g = Double(L[o + 1]) / 255 * (1 - a + a * k.1), b = Double(L[o + 2]) / 255 * (1 - a + a * k.2)
      let vis = a * max(0, min(1, (lum(r, g, b) / lp - 0.25) / 0.6))
      switch mode {
      case "lit": O[o] = UInt8((r * 255).rounded()); O[o + 1] = UInt8((g * 255).rounded()); O[o + 2] = UInt8((b * 255).rounded())
      case "glow": let v = UInt8((vis * 255).rounded()); O[o] = v; O[o + 1] = v; O[o + 2] = v
      case "dark": for (j, gc) in [0.78, 0.97, 0.69].enumerated() { O[o + j] = UInt8(((Double(O[o + j]) / 255 * (1 - vis) + gc * vis) * 255).rounded()) }
      default: break } }
    if mode == "glow" { for i in 0..<(pw * ph) where h[i] == 0 { let o = i * 4; O[o] = 0; O[o + 1] = 0; O[o + 2] = 0 } }
  } else { paint(c, mode: mode) }
  let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: path) as CFURL, UTType.png.identifier as CFString, 1, nil)!
  CGImageDestinationAddImage(d, c.makeImage()!, nil); CGImageDestinationFinalize(d) }

let out = CommandLine.arguments[1], opt = CommandLine.arguments[2], handoff = CommandLine.arguments.dropFirst(3).contains("handoff")
for a in CommandLine.arguments.dropFirst(3) where a.hasPrefix("lang=") {
  LANG = String(a.dropFirst(5)); loadTable(LANG); legendWords()
  if LANG == "zh-Hans" { CJK_BOLD = varFont(SC_SANS, 700); CJK_REG = varFont(SC_SANS, 400) }
  let cjkFiles = ["zh-Hant": "TC", "ja": "JP", "ko": "KR"]
  if let k = cjkFiles[LANG] { CJK_BOLD = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: CJK_SRC + "NotoSans\(k)-Bold.otf") as CFURL) as! [CTFontDescriptor])[0]; CJK_REG = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: CJK_SRC + "NotoSans\(k)-Regular.otf") as CFURL) as! [CTFontDescriptor])[0] }
  if LANG == "ru" { RU_DESC = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: RU_BOLD) as CFURL) as! [CTFontDescriptor])[0]
    RU_REG_DESC = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: RU_REG) as CFURL) as! [CTFontDescriptor])[0]
    RU_COND_DESC = (CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: RU_COND) as CFURL) as! [CTFontDescriptor])[0] }
  // The stair's run arrow (叙事 11-03, narrative/95 §5) and the zh-Hant YOU ARE HERE row used in both places.
  let dn = ["zh-Hans": "下", "zh-Hant": "下", "ja": "下", "ko": "아래", "de": "AB", "fr": "DESC.", "es": "BAJA", "pt-BR": "DESCE", "ru": "ВНИЗ"]
  if let d = dn[LANG] { OVR["DN"] = d }
  if EXIT_SHORT_EVERYWHERE.contains(LANG), let s = EXIT_SHORT[LANG] { OVR["EXIT"] = s }   // the stair-door word on every sheet
  if LANG == "zh-Hans" { OVR["YOU ARE HERE"] = TABLE["YOU ARE HERE"] ?? "您所在位置" }
  if LANG == "zh-Hant" { OVR["YOU ARE HERE"] = "您在此處" } }
for a in CommandLine.arguments.dropFirst(3) where a.hasPrefix("level=") { LEVEL = "LEVEL " + a.dropFirst(6) }
for a in CommandLine.arguments.dropFirst(3) where a.hasPrefix("geom=") {
  GEOM = try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: String(a.dropFirst(5))))) as! [String: Any] }
if CommandLine.arguments.dropFirst(3).contains("draft") { DRAFT = true }
if CommandLine.arguments.dropFirst(3).contains("fit") { FITLOG = true }
for a in CommandLine.arguments.dropFirst(3) where a.hasPrefix("halo=") { HALO_MM = Double(a.dropFirst(5))! }
for a in CommandLine.arguments.dropFirst(3) where a.hasPrefix("phos=") {
  let t = String(a.dropFirst(5))                                                  // RRGGBB, or r,g,b in 0-1 (rev 1 = 0.839,0.871,0.741)
  if t.contains(",") { let c = t.split(separator: ",").map { Double($0)! }; PHOS = (c[0], c[1], c[2]) }
  else { let v = Int(t, radix: 16)!; PHOS = (Double((v >> 16) & 255) / 255, Double((v >> 8) & 255) / 255, Double(v & 255) / 255) } }
switch opt { case "A": buildA(); case "A0": buildA0(); case "A1": buildA1(phase0: false); case "A10": buildA1(phase0: true); case "B": buildB(); default: buildC() }
if handoff {
  // the v3 file names (Tools/lookdev/pack_evac_plan.py reads placard_print_lit.png + placard_glow_mask.png at 2592 x 1674)
  render("\(out)/placard_print_lit.png", pxPerMM: 6, mode: "lit")
  render("\(out)/placard_glow_mask.png", pxPerMM: 6, mode: "glow")
  render("\(out)/placard_lit_preview.png", pxPerMM: 3, mode: "lit")
  render("\(out)/placard_dark_preview.png", pxPerMM: 3, mode: "dark")
  var regs: [[String: Any]] = []
  for r in regionDefs {
    let inside = texts.filter { t in let cx = t.x + t.w / 2, cy = t.base - t.cap / 2; return cx >= r.x && cx <= r.x + r.w && cy >= r.y && cy <= r.y + r.h }
    let cap = inside.map { $0.cap }.min() ?? 0
    regs.append(["id": r.id, "rect": [r.x, r.y, r.w, r.h], "capMm": (cap * 100).rounded() / 100, "texts": inside.count])
  }
  let ex: [String: Any] = ["sheet": [W, H], "regions": regs, "transcript": transcript, "status": "strings signed by 叙事 2026-10-22 (research/narrative/40_floors_exit_tutorial_strings.md §3); layout 平面视觉"]
  let d = try! JSONSerialization.data(withJSONObject: ex, options: [.prettyPrinted, .sortedKeys])
  try! d.write(to: URL(fileURLWithPath: "\(out)/examine.json"))
  print("handoff \(opt): regions \(regs.map { "\($0["id"]!) cap \($0["capMm"]!)" }), transcript \(transcript.count) lines")
  if !MISSING.isEmpty { FileHandle.standardError.write(("UNTRANSLATED (" + LANG + "): " + MISSING.sorted().joined(separator: " | ") + "\n").data(using: .utf8)!) }
  exit(0)
}
render("\(out)/opt\(opt)_lit_6pxmm.png", pxPerMM: 6, mode: "lit")
render("\(out)/opt\(opt)_glow_6pxmm.png", pxPerMM: 6, mode: "glow")
render("\(out)/opt\(opt)_lit_2pxmm.png", pxPerMM: 2, mode: "lit")
render("\(out)/opt\(opt)_dark_2pxmm.png", pxPerMM: 2, mode: "dark")
// legibility: desktop reference 1080p. Walk-up distances at FOV 76 deg: px/mm = 1080 / (2 d tan 38) / 1000.
// EXAMINE base (0.36 m, FOV ~61): 1080 / 423.6 = 2.55 px/mm; EXAMINE zoom (0.184 m): 5.0 px/mm.
let t38 = tan(38.0 * .pi / 180)
for (name, d) in [("d300", 3.0), ("d120", 1.2)] { render("\(out)/opt\(opt)_sim_\(name).png", pxPerMM: 1080.0 / (2 * d * t38) / 1000, mode: "lit") }
render("\(out)/opt\(opt)_sim_examine.png", pxPerMM: 1080.0 / 423.6, mode: "lit")
// sidecar: callouts and every text run (cap mm, measured width) for the board and the EXAMINE regions
var json: [String: Any] = ["option": opt, "sheet_mm": [W, H]]
json["callouts"] = callouts.map { ["n": $0.n, "rule": $0.rule, "x": $0.x, "y": $0.y, "note": $0.note] }
json["texts"] = texts.map { ["s": $0.s, "cap": $0.cap, "x": ($0.x * 100).rounded() / 100, "base": $0.base, "w": ($0.w * 100).rounded() / 100, "face": $0.face] }
let data = try! JSONSerialization.data(withJSONObject: json, options: [.prettyPrinted, .sortedKeys])
try! data.write(to: URL(fileURLWithPath: "\(out)/opt\(opt).json"))
let minCap = texts.map { $0.cap }.min() ?? 0
let overflow = texts.filter { $0.x < 14 || $0.x + $0.w > 418 }.map { $0.s }
print("option \(opt): items \(items.count), texts \(texts.count), min cap \(minCap) mm, rule lines >= 5.0: \(texts.filter { $0.cap >= 5.0 }.count), overflow: \(overflow)")
if !MISSING.isEmpty { FileHandle.standardError.write(("UNTRANSLATED (" + LANG + "): " + MISSING.sorted().joined(separator: " | ") + "\n").data(using: .utf8)!) }
