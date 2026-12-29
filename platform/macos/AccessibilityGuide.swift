import AppKit
import SwiftUI

private final class AppIcon: NSImageView, NSDraggingSource {
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override var mouseDownCanMoveWindow: Bool { false }

    override func resetCursorRects() {
        addCursorRect(bounds, cursor: .openHand)
    }

    override func mouseDragged(with event: NSEvent) {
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
    func makeNSView(context: Context) -> NSImageView {
        let icon = AppIcon(image: NSApp.applicationIconImage)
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
    var body: some View {
        VStack(spacing: 12) {
            DraggableIcon()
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
    private var opening: Task<Void, Never>?

    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }

    init() {
        let view = NSHostingView(rootView: Instructions())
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
        opening?.cancel()
        super.close()
    }

    func openSettings() {
        // The AX prompt can be suppressed after the first request. Always navigate directly.
        let url = URL(string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility")!
        opening?.cancel()
        opening = Task {
            do {
                let settings = try await NSWorkspace.shared.open(url, configuration: .init())
                // Launch Services can finish before Settings creates its window.
                var target: NSRect?
                for _ in 0..<10 {
                    target = settingsFrame(pid: settings.processIdentifier)
                    if target != nil { break }
                    try await Task.sleep(for: .milliseconds(200))
                }
                try Task.checkCancellation()
                position(beside: target)
                orderFrontRegardless()
            } catch {
                guard !Task.isCancelled else { return }
                let alert = NSAlert()
                alert.messageText = "Không thể mở Cài đặt hệ thống"
                alert.informativeText = "Trong Quyền riêng tư & Bảo mật, mở Trợ năng (hoặc Điều khiển thiết bị và truy cập dữ liệu) rồi bật SKey."
                alert.runModal()
            }
        }
    }

    // Window bounds are public even before AX trust. Quartz measures down from
    // the primary display's top edge; AppKit measures up from its bottom edge.
    private func settingsFrame(pid: pid_t) -> NSRect? {
        guard let top = NSScreen.screens.first?.frame.maxY,
              let windows = CGWindowListCopyWindowInfo(.optionOnScreenOnly, kCGNullWindowID)
                as? [[String: Any]] else { return nil }
        for window in windows where window[kCGWindowOwnerPID as String] as? pid_t == pid
            && window[kCGWindowLayer as String] as? Int == 0 {
            guard let bounds = window[kCGWindowBounds as String] as? NSDictionary,
                  var rect = CGRect(dictionaryRepresentation: bounds),
                  rect.width > 0, rect.height > 0 else { continue }
            rect.origin.y = top - rect.maxY
            return rect
        }
        return nil
    }

    private func position(beside target: NSRect?) {
        let display = target.flatMap { rect in
            NSScreen.screens.first { $0.frame.contains(NSPoint(x: rect.midX, y: rect.midY)) }
        }
        guard let screen = display ?? NSScreen.main else { return }
        let visible = screen.visibleFrame
        let rect = target ?? visible
        // On narrow displays prefer overlapping the sidebar to covering the switches.
        let right = rect.maxX + 16
        let x = right + frame.width <= visible.maxX ? right : rect.minX - 16 - frame.width
        let y = rect.midY - frame.height / 2
        setFrameOrigin(NSPoint(x: max(visible.minX, min(x, visible.maxX - frame.width)),
                               y: max(visible.minY, min(y, visible.maxY - frame.height))))
    }
}
