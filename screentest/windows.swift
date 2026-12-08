// Screen test: prints every window that is on the screen right now (front first): whose it is, its layer, its place.
import Cocoa

let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
var out: [String] = []
for one in list {
    let owner = one[kCGWindowOwnerName as String] as? String ?? "?"
    let layer = one[kCGWindowLayer as String] as? Int ?? 0
    let box = one[kCGWindowBounds as String] as? [String: Any] ?? [:]
    let x = box["X"] as? Double ?? 0, y = box["Y"] as? Double ?? 0
    let w = box["Width"] as? Double ?? 0, h = box["Height"] as? Double ?? 0
    if w < 40 && h < 40 { continue }
    out.append("\(owner)[\(layer)] \(Int(w))x\(Int(h))+\(Int(x))+\(Int(y))")
}
print(out.prefix(14).joined(separator: " | "))
