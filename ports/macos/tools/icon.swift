import AppKit

// Use the same vector artwork at every Finder and Retina resolution.
let args = CommandLine.arguments
let source = URL(fileURLWithPath: args[1])
let target = URL(fileURLWithPath: args[2])
guard let image = NSImage(contentsOf: source) else { fatalError("Cannot load icon artwork") }
if target.pathExtension == "iconset" {
    try FileManager.default.createDirectory(at: target, withIntermediateDirectories: true)
    for points in [16, 32, 128, 256, 512] {
        for scale in [1, 2] {
            let pixels = points * scale
            let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: pixels, pixelsHigh: pixels,
                bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
            NSGraphicsContext.saveGraphicsState()
            NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
            let bounds = NSRect(x: 0, y: 0, width: pixels, height: pixels)
            NSColor.clear.setFill()
            bounds.fill()
            let margin = CGFloat(pixels) / 10
            image.draw(in: bounds.insetBy(dx: margin, dy: margin))
            NSGraphicsContext.restoreGraphicsState()
            let suffix = scale == 2 ? "@2x" : ""
            let name = "icon_\(points)x\(points)\(suffix).png"
            try bitmap.representation(using: .png, properties: [:])!.write(to: target.appendingPathComponent(name))
        }
    }
} else {
    guard target.pathExtension == "dmg",
          NSWorkspace.shared.setIcon(image, forFile: target.path, options: []) else {
        fatalError("Could not set Finder icon on disk image")
    }
}
