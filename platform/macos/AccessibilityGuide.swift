import AppKit
import SwiftUI

private final class AppIcon: NSImageView, NSDraggingSource {
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override var mouseDownCanMoveWindow: Bool { false }

    override func resetCursorRects() {
        addCursorRect(bounds, cursor: .openHand)
    }

    override func mouseDragged(with event: NSEvent) {
        (window as? AccessibilityGuide)?.stopArrow()
        let item = NSDraggingItem(pasteboardWriter: Bundle.main.bundleURL as NSURL)
        item.setDraggingFrame(bounds, contents: image)
        beginDraggingSession(with: [item], event: event, source: self)
    }

    func draggingSession(_ session: NSDraggingSession,
                         sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation {
        .copy
    }
}

private struct DraggableIcon: NSViewRepresentable {
    let icon: AppIcon

    func makeNSView(context: Context) -> NSImageView {
        icon.imageScaling = .scaleProportionallyUpOrDown
        icon.setAccessibilityLabel("Kéo SKey vào danh sách quyền")
        return icon
    }

    func updateNSView(_ view: NSImageView, context: Context) {}

    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NSImageView, context: Context) -> CGSize? {
        CGSize(width: 72, height: 72)
    }
}

private struct Instructions: View {
    let icon: AppIcon

    var body: some View {
        VStack(spacing: 12) {
            DraggableIcon(icon: icon)
                .padding(8)
                .background(.quaternary, in: RoundedRectangle(cornerRadius: 23))
                .overlay {
                    RoundedRectangle(cornerRadius: 23)
                        .strokeBorder(.secondary, style: StrokeStyle(lineWidth: 1, dash: [4, 4]))
                        .allowsHitTesting(false)
                }
            Text("Kéo **SKey** vào danh sách,\nrồi bật công tắc.")
            Text("Đã có SKey? Bỏ qua bước kéo.")
                .font(.callout).foregroundStyle(.secondary)
        }
        .multilineTextAlignment(.center)
        .padding(18).frame(width: 244).fixedSize(horizontal: false, vertical: true)
    }
}

final class AccessibilityGuide: NSPanel {
    private let icon = AppIcon(image: NSApp.applicationIconImage)
    private var tracking: Task<Void, Never>?
    private var arrow: DropArrow?

    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }

    init() {
        let view = NSHostingView(rootView: Instructions(icon: icon))
        super.init(contentRect: NSRect(origin: .zero, size: view.fittingSize),
                   styleMask: [.titled, .closable, .nonactivatingPanel], backing: .buffered, defer: false)
        title = "Cấp quyền cho SKey"
        contentView = view
        isReleasedWhenClosed = false
        hidesOnDeactivate = false
        level = .floating
        collectionBehavior = [.moveToActiveSpace, .fullScreenAuxiliary]
    }

    override func close() {
        tracking?.cancel()
        tracking = nil
        stopArrow()
        if isVisible { super.close() }
    }

    fileprivate func stopArrow() {
        guard let arrow else { return }
        removeChildWindow(arrow)
        arrow.close()
        self.arrow = nil
    }

    func openSettings() {
        // The AX prompt can be suppressed after the first request. Always navigate directly.
        let url = URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility")!
        tracking?.cancel()
        stopArrow()
        tracking = Task {
            do {
                let settings = try await NSWorkspace.shared.open(url, configuration: .init())
                await follow(settings)
            } catch {
                guard !Task.isCancelled else { return }
                let alert = NSAlert()
                alert.messageText = "Không thể mở Cài đặt hệ thống"
                alert.informativeText = "Trong Quyền riêng tư & Bảo mật, mở Trợ năng (hoặc Điều khiển thiết bị và truy cập dữ liệu) rồi bật SKey."
                alert.runModal()
            }
        }
    }

    // Launch Services may return before Settings has a visible window. Once
    // shown, end the hint if Settings loses focus, closes or becomes covered.
    private func follow(_ settings: NSRunningApplication) async {
        var previous: NSRect?
        let deadline = ContinuousClock.now + .seconds(3)
        while !Task.isCancelled {
            if settings.isActive, let target = settingsFrame(pid: settings.processIdentifier) {
                if target != previous { position(beside: target) }
                if previous == nil {
                    orderFrontRegardless()
                    let pointer = DropArrow()
                    addChildWindow(pointer, ordered: .above)
                    arrow = pointer
                }
                previous = target
                pointToList(in: target)
            } else if previous != nil || .now >= deadline {
                close()
                return
            }
            try? await Task.sleep(for: .milliseconds(200))
        }
    }

    // Window bounds are public even before AX trust. Quartz measures down from
    // the primary display's top edge; AppKit measures up from its bottom edge.
    private func settingsFrame(pid: pid_t) -> NSRect? {
        guard let top = NSScreen.screens.first?.frame.maxY,
              let windows = CGWindowListCopyWindowInfo(.optionOnScreenOnly, kCGNullWindowID)
                as? [[String: Any]] else { return nil }
        // Quartz returns windows front to back. Ignore our own floating views.
        let appLayers = NSWindow.Level.normal.rawValue...NSWindow.Level.floating.rawValue
        var covers = [NSRect]()
        for window in windows {
            guard let owner = window[kCGWindowOwnerPID as String] as? pid_t, owner != getpid(),
                  let layer = window[kCGWindowLayer as String] as? Int, appLayers.contains(layer),
                  let bounds = window[kCGWindowBounds as String] as? NSDictionary,
                  var rect = CGRect(dictionaryRepresentation: bounds) else { continue }
            if owner == pid && layer == 0 {
                // A small alert in front of the list isn't the drop destination.
                guard rect.width >= 500, rect.height >= 300,
                      !covers.contains(where: { $0.intersects(rect) }) else { return nil }
                rect.origin.y = top - rect.maxY
                return rect
            }
            if rect.width >= 100, rect.height >= 100 { covers.append(rect) }
        }
        return nil
    }

    private func pointToList(in target: NSRect) {
        guard let arrow else { return }
        let tile = convertToScreen(icon.convert(icon.bounds, to: nil))
        // Aim between the labels and switches in Settings' detail column.
        let end = NSPoint(x: target.minX + target.width * 0.72, y: target.midY)
        let start = NSPoint(x: tile.midX > end.x ? tile.minX - 12 : tile.maxX + 12, y: tile.midY)
        arrow.point(from: start, to: end)
    }

    private func position(beside rect: NSRect) {
        let display = NSScreen.screens.first { $0.frame.contains(NSPoint(x: rect.midX, y: rect.midY)) }
        guard let screen = display ?? NSScreen.main else { return }
        let visible = screen.visibleFrame
        // On narrow displays prefer overlapping the sidebar to covering the switches.
        let right = rect.maxX + 16
        let x = right + frame.width <= visible.maxX ? right : rect.minX - 16 - frame.width
        let y = rect.midY - frame.height / 2
        setFrameOrigin(NSPoint(x: max(visible.minX, min(x, visible.maxX - frame.width)),
                               y: max(visible.minY, min(y, visible.maxY - frame.height))))
    }
}

// A transparent child lets the stroke extend beyond the guide without ever
// becoming the hit target of a click or the file drag.
private final class DropArrow: NSPanel {
    private var destination = NSPoint.zero
    private var origin = NSPoint.zero
    private var still = false

    init() {
        super.init(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel],
                   backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        ignoresMouseEvents = true
        animationBehavior = .none
        isReleasedWhenClosed = false
        contentView?.wantsLayer = true
    }

    func point(from start: NSPoint, to end: NSPoint) {
        let reduce = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        guard origin != start || destination != end || still != reduce else { return }
        origin = start
        destination = end
        still = reduce
        let bounds = NSRect(x: min(start.x, end.x) - 26, y: min(start.y, end.y) - 32,
                            width: abs(end.x - start.x) + 52, height: abs(end.y - start.y) + 124)
        setFrame(bounds, display: true)
        let tail = NSPoint(x: start.x - bounds.minX, y: start.y - bounds.minY)
        let tip = NSPoint(x: end.x - bounds.minX, y: end.y - bounds.minY)
        let direction: CGFloat = start.x < end.x ? 1 : -1

        // Bow upward, then land in the list. Extend the tip on the same
        // tangent as the shaft so the tail stays anchored to the icon.
        func path(reach: CGFloat) -> CGPath {
            let path = CGMutablePath()
            let head = NSPoint(x: tip.x + reach * direction, y: tip.y - reach * 0.8)
            path.move(to: tail)
            path.addCurve(to: head,
                control1: NSPoint(x: tail.x + 68 * direction, y: tail.y + 68),
                control2: NSPoint(x: tip.x - 90 * direction, y: tip.y + 72))
            path.move(to: NSPoint(x: head.x - 22 * direction, y: head.y - 2))
            path.addLine(to: head)
            path.addLine(to: NSPoint(x: head.x - 3 * direction, y: head.y + 22))
            return path
        }

        let stroke = path(reach: 0)
        let motion = CABasicAnimation(keyPath: "path")
        motion.fromValue = stroke
        motion.toValue = path(reach: 14)
        motion.duration = 0.85
        motion.timingFunction = CAMediaTimingFunction(name: .easeInEaseOut)
        motion.autoreverses = true
        motion.repeatCount = .infinity
        contentView?.layer?.sublayers = nil
        for outline in [true, false] {
            let line = CAShapeLayer()
            line.path = stroke
            line.fillColor = nil
            line.lineCap = .round
            line.lineJoin = .round
            line.lineWidth = outline ? 9 : 5
            line.strokeColor = (outline ? NSColor.white : NSColor.systemBlue).cgColor
            if outline {
                line.shadowOpacity = 0.22
                line.shadowOffset = CGSize(width: 0, height: -2)
                line.shadowRadius = 3
            }
            if !reduce { line.add(motion, forKey: "reach") }
            contentView?.layer?.addSublayer(line)
        }
    }
}
