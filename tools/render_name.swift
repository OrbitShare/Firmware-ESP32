// Draws a partner's name for the screen's ribbon: white on black, centred,
// one or two lines, as large as fits. macOS shapes Thai marks properly and
// breaks lines between Thai words. "|" forces a line break.
// Usage: swift tools/render_name.swift "ชื่อร้าน" out.png
import AppKit

let args = CommandLine.arguments
guard args.count == 3 else { fputs("usage: render_name.swift NAME out.png\n", stderr); exit(2) }
let name = args[1].replacingOccurrences(of: "|", with: "\n")
let W = 130, H = 40
let fontURL = URL(fileURLWithPath: #filePath).absoluteURL
  .deletingLastPathComponent().deletingLastPathComponent()
  .appendingPathComponent("assets/LINESeedSansTH_A_Bd.ttf")
CTFontManagerRegisterFontsForURL(fontURL as CFURL, .process, nil)
let descriptors = CTFontManagerCreateFontDescriptorsFromURL(fontURL as CFURL) as! [CTFontDescriptor]

// Lay the name out at one size; nil when it needs more than two lines or room.
func layout(_ size: CGFloat) -> [CTLine]? {
  let font = CTFontCreateWithFontDescriptor(descriptors[0], size, nil)
  let text = NSAttributedString(
    string: name, attributes: [.font: font, .foregroundColor: NSColor.white])
  let setter = CTTypesetterCreateWithAttributedString(text)
  var lines: [CTLine] = []
  var start = 0
  while start < text.length {
    let count = CTTypesetterSuggestLineBreak(setter, start, Double(W))
    let line = CTTypesetterCreateLine(setter, CFRange(location: start, length: count))
    let width = CTLineGetTypographicBounds(line, nil, nil, nil) - CTLineGetTrailingWhitespaceWidth(line)
    lines.append(line)
    if width > Double(W) || lines.count > 2 { return nil }
    // A break inside a word means the word does not fit at this size.
    let end = start + count
    if end < text.length {
      let s = name as NSString
      var inside = true
      s.enumerateSubstrings(in: NSRange(location: 0, length: s.length), options: .byWords) { _, r, _, _ in
        if r.location + r.length == end || r.location == end { inside = false }
      }
      if s.character(at: end - 1) == 32 || s.character(at: end - 1) == 10 { inside = false }
      if inside { return nil }
    }
    start = end
  }
  let lineHeight = size * 1.28
  return CGFloat(lines.count) * lineHeight <= CGFloat(H) - 1 ? lines : nil
}

var size: CGFloat = 20
var lines = layout(size)
while lines == nil && size > 10 { size -= 0.5; lines = layout(size) }
guard let fitted = lines else {
  fputs("error: the name is too long for the screen; use a shorter one or split it with |\n", stderr)
  exit(1)
}

let ctx = CGContext(
  data: nil, width: W, height: H, bitsPerComponent: 8, bytesPerRow: W,
  space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue)!
ctx.setFillColor(gray: 0, alpha: 1)
ctx.fill(CGRect(x: 0, y: 0, width: W, height: H))
// Centre the block of ink (not the font's line box, which sits high in Thai).
let bounds = fitted.map { CTLineGetImageBounds($0, ctx) }
let step = size * 1.28
var top = -CGFloat.greatestFiniteMagnitude, bottom = CGFloat.greatestFiniteMagnitude
for (i, b) in bounds.enumerated() {
  top = max(top, -CGFloat(i) * step + b.maxY)
  bottom = min(bottom, -CGFloat(i) * step + b.minY)
}
let first = (CGFloat(H) - (top - bottom)) / 2 - bottom
for (i, line) in fitted.enumerated() {
  let width = CTLineGetTypographicBounds(line, nil, nil, nil) - CTLineGetTrailingWhitespaceWidth(line)
  ctx.textPosition = CGPoint(x: CGFloat((Double(W) - width) / 2), y: first - CGFloat(i) * step)
  CTLineDraw(line, ctx)
}
let rep = NSBitmapImageRep(cgImage: ctx.makeImage()!)
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: args[2]))
print("size \(size), lines \(fitted.count)")
