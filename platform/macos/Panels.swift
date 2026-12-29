import AppKit
import ServiceManagement
import SwiftUI
import UniformTypeIdentifiers

// AppKit exposes per-segment help and equal widths, including on macOS 13.
private struct Choices: NSViewRepresentable {
    let label: String
    let items: [(name: String, help: String)]
    @Binding var selection: Int

    @MainActor final class Coordinator: NSObject {
        var selection: Binding<Int>
        init(_ selection: Binding<Int>) { self.selection = selection }
        @objc func choose(_ sender: NSSegmentedControl) {
            selection.wrappedValue = sender.selectedSegment
        }
    }

    func makeCoordinator() -> Coordinator { Coordinator($selection) }

    func makeNSView(context: Context) -> NSSegmentedControl {
        let control = NSSegmentedControl(labels: items.map(\.name), trackingMode: .selectOne,
                                         target: context.coordinator, action: #selector(Coordinator.choose))
        control.controlSize = .large
        control.segmentDistribution = .fillEqually
        control.setAccessibilityLabel(label)
        return control
    }

    func updateNSView(_ control: NSSegmentedControl, context: Context) {
        context.coordinator.selection = $selection
        control.selectedSegment = selection
        for i in items.indices { control.setToolTip(items[i].help, forSegment: i) }
    }

    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NSSegmentedControl, context: Context) -> CGSize? {
        let size = nsView.intrinsicContentSize
        return CGSize(width: proposal.width ?? size.width, height: max(30, size.height))
    }
}

@MainActor
struct TypingPanel: View {
    @Binding var options: KeyboardPreferences

    private var vni: Bool { options.method == UInt8(SK_VNI) }

    private func group<Content: View>(@ViewBuilder _ content: () -> Content) -> some View {
        VStack(spacing: 0, content: content)
            .padding(.horizontal, 14)
            .background(.primary.opacity(0.045), in: RoundedRectangle(cornerRadius: 13))
            .overlay {
                RoundedRectangle(cornerRadius: 13).strokeBorder(.primary.opacity(0.12), lineWidth: 0.5)
                    .allowsHitTesting(false)
            }
    }

    var body: some View {
        VStack(spacing: 16) {
            VStack(spacing: 10) {
                Choices(label: "Gõ Tiếng Việt mặc định", items: [
                    ("Tiếng Việt", "Gõ tiếng Việt bằng bàn phím ABC."),
                    ("Tiếng Anh", "Giữ nguyên phím gõ.")
                ], selection: Binding(get: { options.enabled ? 0 : 1 }, set: { options.enabled = $0 == 0 }))
                Choices(label: "Kiểu gõ", items: [
                    ("Telex", options.custom.fjwz ? "as → á, dd → đ, giữ nguyên w, tw → tư." : "as → á, dd → đ, w → ư, tw → tư."),
                    ("VNI", "a1 → á, d9 → đ."),
                    ("Simple Telex 1", "Giữ nguyên w và tw, uw → ư."),
                    ("Simple Telex 2", "Giữ nguyên w, tw → tư, uw → ư.")
                ], selection: $options.methodIndex)
            }

            group {
                shortcuts
                Divider()
                HStack {
                    Text("Đặt dấu")
                    Spacer()
                    Picker("Đặt dấu", selection: $options.modern) {
                        Text("Hòa").tag(false)
                        Text("Hoà").tag(true)
                    }.pickerStyle(.segmented).labelsHidden().frame(width: 168, alignment: .trailing)
                }
                .frame(minHeight: 43)
                .help(vni ? "Hoa2 → Hòa hoặc Hoà." : "Hoaf → Hòa hoặc Hoà.")
            }

            group {
                HStack(alignment: .top, spacing: 16) {
                    VStack(spacing: 0) {
                        setting("Tự khôi phục từ tiếng Anh", $options.custom.spelling,
                                vni ? "Giữ nguyên ba2c thay vì bàc." : "Giữ nguyên text thay vì tẽt.")
                        if options.custom.spelling || options.methodIndex == 0 {
                            Divider()
                            setting("Cho phép F, J, W, Z", $options.custom.fjwz,
                                    options.custom.spelling ? (vni ? "Cho phép fa1 → fá." : "Cho phép fas → fá.")
                                        : "Giữ nguyên w đầu từ: wa thay vì ưa.")
                                .accessibilityLabel("Cho phép F, J, W, Z làm phụ âm đầu")
                        }
                        Divider()
                        setting("Đặt dấu tự do", $options.custom.freeTone,
                                vni ? "Gõ dấu cuối từ: tie6ng1 → tiếng." : "Gõ dấu cuối từ: tieengs → tiếng.")
                        Divider()
                        setting("Gõ tắt", $options.custom.expand, "Gõ từ viết tắt rồi nhấn cách, ví dụ vn → Việt Nam.")
                        if options.custom.expand {
                            Divider()
                            setting("Cả khi tắt tiếng Việt", $options.custom.expandEnglish,
                                    "Dùng từ viết tắt ngay cả khi chọn Tiếng Anh.")
                        }
                    }
                    Divider()
                    VStack(spacing: 0) {
                        setting("Hỗ trợ ô có gợi ý", $options.custom.autocomplete, "Xóa gợi ý đang chọn khi gõ, ví dụ trong thanh địa chỉ.")
                        Divider()
                        setting("Nhớ V/E theo ứng dụng", $options.custom.remember, "Nhớ chế độ riêng, ví dụ V trong Mail, E trong Terminal.")
                            .accessibilityLabel("Nhớ Việt / Anh theo ứng dụng")
                        Divider()
                        setting("Tắt trong game", $options.custom.detectGames, "Tự tắt bộ gõ trong trò chơi, kể cả game Steam.")
                            .accessibilityLabel("Tự loại trừ trò chơi")
                        Divider()
                        LoginItem()
                    }
                }
            }
        }
    }

    private func setting(_ title: String, _ value: Binding<Bool>, _ hint: String) -> some View {
        Toggle(isOn: value) {
            HStack { Text(title); Spacer() }
        }
        .toggleStyle(.switch).frame(minHeight: 43).help(hint)
    }

    @ViewBuilder private var shortcuts: some View {
        HStack {
            Text("Phím chuyển Việt / Anh")
            Spacer()
            if options.custom.toggle != .toggle || options.custom.restore != .escape || !options.escapeRestores {
                Button("Mặc định") {
                    var next = options
                    next.custom.toggle = .toggle
                    next.custom.restore = .escape
                    next.escapeRestores = true
                    options = next
                }
                .accessibilityLabel("Dùng phím mặc định")
                .help("Đặt lại cả hai phím: ⌃⇧ Space và Esc.")
            }
            if options.custom.toggle != .cleared {
                Button("Xóa") { options.custom.toggle = .cleared }
                    .help("Bỏ phím chuyển Việt / Anh.")
            }
            Recorder(key: $options.custom.toggle, other: options.custom.restore, label: "Chuyển Việt / Anh")
        }
        .frame(minHeight: 43)
        .help("Bấm để ghi, ví dụ ⌃⇧ hoặc F8. Nhấn Esc để hủy.")
        Divider()
        HStack {
            Toggle("Khôi phục từ đang gõ", isOn: $options.escapeRestores).toggleStyle(.checkbox)
                .accessibilityLabel("Khôi phục chữ gốc")
            Spacer()
            if options.escapeRestores {
                if options.custom.restore != .escape {
                    Button("Esc") { options.custom.restore = .escape }
                        .help("Đặt lại phím khôi phục về Esc.")
                }
                Recorder(key: $options.custom.restore, other: options.custom.toggle, label: "Khôi phục chữ gốc")
            }
        }
        .frame(minHeight: 43)
        .help(vni ? "Nhấn phím này để trả tiếng về tie61ng." : "Nhấn phím này để trả tiếng về tieesng.")
    }
}

@MainActor
private struct LoginItem: View {
    @State private var status = SMAppService.mainApp.status
    @State private var error = ""

    private func setEnabled(_ enabled: Bool) {
        let service = SMAppService.mainApp
        do {
            if enabled { try service.register() }
            else { try service.unregister() }
            error = ""
        } catch {
            self.error = "Hãy đặt SKey trong Ứng dụng rồi thử lại. " + error.localizedDescription
        }
        status = service.status
    }

    var body: some View {
        Toggle(isOn: Binding(
            get: { status == .enabled || status == .requiresApproval }, set: { setEnabled($0) })) {
            HStack { Text("Mở SKey khi đăng nhập"); Spacer() }
        }
        .toggleStyle(.switch).frame(minHeight: 43)
        .help("Tự mở SKey khi đăng nhập vào macOS.")
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            status = SMAppService.mainApp.status
        }
        if status == .requiresApproval || !error.isEmpty {
            Text(error.isEmpty ? "Cho phép SKey trong Mục đăng nhập để hoàn tất." : error)
                .font(.callout).foregroundStyle(.secondary)
            Button("Mở Mục đăng nhập…") { SMAppService.openSystemSettingsLoginItems() }
        }
    }
}

@MainActor
struct AppsPanel: View {
    @Binding var custom: Customization
    @State private var message = ""

    private var appIDs: [String] {
        Set(custom.modes.keys).union(custom.remembered.keys).sorted()
    }

    private func chooseApplication() {
        let panel = NSOpenPanel()
        panel.title = "Chọn ứng dụng"
        panel.allowedContentTypes = [.applicationBundle]
        panel.directoryURL = URL(fileURLWithPath: "/Applications")
        guard panel.runModal() == .OK, let url = panel.url else { return }
        guard let id = Bundle(url: url)?.bundleIdentifier, !id.isEmpty else {
            message = "Không đọc được định danh ứng dụng."
            return
        }
        if custom.modes[id] == nil { custom.modes[id] = .automatic }
        message = ""
    }

    private func row(_ id: String) -> some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 3) {
                Text(id).font(.body).lineLimit(1).truncationMode(.middle).help(id)
                if custom.remember, let on = custom.remembered[id] {
                    Text(on ? "Lần cuối · Việt" : "Lần cuối · Anh")
                        .font(.caption).foregroundStyle(.secondary)
                }
            }
            Spacer()
            Picker("Quy tắc \(id)", selection: Binding(
                get: { custom.modes[id] ?? .automatic },
                set: { custom.modes[id] = $0 })) {
                ForEach(AppMode.allCases, id: \.self) { mode in Text(mode.rawValue).tag(mode) }
            }
            .labelsHidden().frame(width: 122)
            .help("Luôn Việt hoặc Luôn Anh ghi đè quy tắc tự loại trừ.")
            Button {
                var next = custom
                next.remembered[id] = nil
                next.modes[id] = nil
                custom = next
            } label: { Image(systemName: "minus.circle") }
            .buttonStyle(.borderless).help("Xóa quy tắc và trạng thái đã nhớ")
            .accessibilityLabel("Xóa \(id)")
        }
    }

    var body: some View {
        Section("Quy tắc theo ứng dụng") {
            Button(action: chooseApplication) { Label("Thêm ứng dụng…", systemImage: "plus") }
            if !message.isEmpty { Text(message).foregroundStyle(.secondary).font(.caption) }
            ForEach(appIDs, id: \.self) { id in row(id) }
        }
    }
}

@MainActor
struct MacroPanel: View {
    @Binding var custom: Customization
    let scroll: ScrollViewProxy
    @State private var editing: String?
    @State private var key = ""
    @State private var text = ""
    @State private var message = ""
    @State private var candidate: [String: String]?
    @State private var confirmImport = false

    private var valid: Bool {
        MacroFile.valid(key: key, value: text)
            && (key.lowercased() == editing || custom.macros[key.lowercased()] == nil)
            && (editing != nil || custom.macros.count < MacroFile.maxEntries)
    }

    private func select(_ index: String?) {
        editing = index
        key = index ?? ""
        text = index.flatMap { custom.macros[$0] } ?? ""
        message = ""
    }

    private func save() {
        guard valid else { return }
        var next = custom
        if let prior = editing { next.macros[prior] = nil }
        next.macros[key.lowercased()] = text
        custom = next
        select(nil)
    }

    private func load() {
        let panel = NSOpenPanel()
        panel.title = "Nhập bảng gõ tắt"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            let info = try url.resourceValues(forKeys: [.fileSizeKey, .isRegularFileKey])
            guard info.isRegularFile == true, let bytes = info.fileSize, bytes <= MacroFile.maxBytes else {
                throw MacroFile.Problem("Hãy chọn một tệp văn bản tối đa 16 MB.")
            }
            candidate = try MacroFile.imported(Data(contentsOf: url), into: custom.macros)
            confirmImport = true
        } catch { message = error.localizedDescription }
    }

    private func export() {
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "SKey-macros.txt"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do { try MacroFile.exported(custom.macros).write(to: url, options: .atomic) }
        catch { message = error.localizedDescription }
    }

    var body: some View {
        Section(editing == nil ? "Thêm từ" : "Chỉnh sửa") {
            TextField("Viết tắt", text: $key).id("macro-editor")
                .help("Dùng 1–32 chữ cái A–Z hoặc số, ví dụ vn.")
            TextField("Nội dung thay thế", text: $text, axis: .vertical).lineLimit(2...4)
                .help("Tối đa 1.024 đơn vị UTF-16, ví dụ Việt Nam.")
            HStack {
                Spacer()
                if editing != nil { Button("Hủy") { select(nil) } }
                Button(editing == nil ? "Thêm" : "Lưu", action: save).disabled(!valid)
            }
        }
        Section("Bảng gõ tắt") {
            HStack {
                Button("Nhập từ tệp…", action: load)
                Button("Xuất…", action: export).disabled(custom.macros.isEmpty)
                Spacer()
                Text("\(custom.macros.count) mục").foregroundStyle(.secondary)
            }
            if !message.isEmpty { Text(message).font(.caption).foregroundStyle(.secondary) }
            ForEach(custom.macros.keys.sorted(), id: \.self) { id in
                HStack {
                    Button {
                        select(id)
                        scroll.scrollTo("macro-editor", anchor: .top)
                    } label: {
                        HStack {
                            Text(id).fontWeight(.medium).lineLimit(1).frame(width: 95, alignment: .leading)
                            Text(custom.macros[id] ?? "").lineLimit(1).foregroundStyle(.secondary)
                            Spacer()
                        }.contentShape(Rectangle())
                    }.buttonStyle(.plain).help("Chỉnh sửa")
                    Button {
                        custom.macros[id] = nil
                        if editing == id { select(nil) }
                    } label: { Image(systemName: "minus.circle") }
                    .buttonStyle(.borderless).accessibilityLabel("Xóa \(id)")
                }
            }
        }
        .alert("Gộp bảng gõ tắt?", isPresented: $confirmImport) {
            Button("Gộp") {
                if let merged = candidate { custom.macros = merged; select(nil) }
                candidate = nil
            }
            Button("Hủy", role: .cancel) { candidate = nil }
        } message: {
            Text("Các từ trùng sẽ dùng nội dung mới. Sau khi gộp có \(candidate?.count ?? 0) mục.")
        }
    }
}

// Only the focused recorder button handles shortcut capture. No monitors.
private final class CaptureButton: NSButton {
    var accept: (KeyChord) -> Bool = { _ in false }
    var label = ""
    override func accessibilityLabel() -> String? { label + ": " + title }
    var current = "" { didSet { if !recording { title = current } } }
    private var gesture = ModifierGesture()
    private var recording = false
    override var acceptsFirstResponder: Bool { true }

    @objc func beginCapture() {
        guard window?.makeFirstResponder(self) == true else { return }
        gesture = ModifierGesture()
        recording = true
        title = "Nhấn tổ hợp…"
    }

    override func resignFirstResponder() -> Bool {
        recording = false
        title = current
        return super.resignFirstResponder()
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if recording { keyDown(with: event); return true }
        return super.performKeyEquivalent(with: event)
    }

    override func flagsChanged(with event: NSEvent) {
        guard recording else { super.flagsChanged(with: event); return }
        guard let chord = gesture.change(KeyChord.flags(event)) else { return }
        guard accept(chord) else { title = "Phím đã dùng"; return }
        recording = false
        title = current
        window?.makeFirstResponder(nil)
    }

    override func keyDown(with event: NSEvent) {
        guard recording else { super.keyDown(with: event); return }
        gesture.cancel()
        let flags = KeyChord.flags(event)
        if event.keyCode != 53 {
            guard let chord = KeyChord.capture(code: event.keyCode, modifiers: flags,
                                               characters: event.charactersIgnoringModifiers ?? "")
            else { title = "Phím không hợp lệ"; return }
            guard accept(chord) else { title = "Phím đã dùng"; return }
        }
        recording = false
        title = current
        window?.makeFirstResponder(nil)
    }
}

private struct Recorder: NSViewRepresentable {
    @Binding var key: KeyChord
    let other: KeyChord
    let label: String

    func sizeThatFits(_ proposal: ProposedViewSize, nsView: CaptureButton, context: Context) -> CGSize? {
        CGSize(width: 168, height: 28)
    }

    func makeNSView(context: Context) -> CaptureButton {
        let button = CaptureButton()
        button.target = button
        button.action = #selector(CaptureButton.beginCapture)
        button.bezelStyle = .rounded
        return button
    }

    func updateNSView(_ button: CaptureButton, context: Context) {
        button.isEnabled = context.environment.isEnabled
        button.current = key.title
        button.label = label
        button.accept = { chord in
            guard !other.matches(chord.code, chord.modifiers) else { return false }
            key = chord
            return true
        }
    }
}
