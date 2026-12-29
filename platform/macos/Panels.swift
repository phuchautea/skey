import AppKit
import SwiftUI
import UniformTypeIdentifiers

@MainActor
struct TypingPanel: View {
    @Binding var options: KeyboardPreferences

    var body: some View {
        Section {
            Toggle("Gõ Tiếng Việt mặc định", isOn: $options.enabled)
            Picker("Kiểu gõ", selection: $options.methodIndex) {
                ForEach(KeyboardPreferences.methods.indices, id: \.self) { i in
                    Text(KeyboardPreferences.methods[i]).tag(i)
                }
            }
            Picker("Đặt dấu", selection: $options.modern) {
                Text("Hòa").tag(false)
                Text("Hoà").tag(true)
            }.pickerStyle(.segmented)
        } header: {
            Text("Cách nhập")
        } footer: {
            Text("Dùng bàn phím ABC. Bấm biểu tượng V/E trên thanh menu để đổi nhanh chế độ cho ứng dụng hiện tại.")
        }
        Section {
            Toggle("Tự khôi phục từ tiếng Anh", isOn: $options.custom.spelling)
            Toggle("Đặt dấu tự do", isOn: $options.custom.freeTone)
            Toggle("Cho phép F, J, W, Z làm phụ âm đầu", isOn: $options.custom.fjwz)
        } header: {
            Text("Khi gõ")
        } footer: {
            Text("Tự trả phím gốc khi gõ từ tiếng Anh hoặc sai âm tiết tiếng Việt.")
        }
        Section("Tương thích") {
            Toggle("Hỗ trợ ô có gợi ý", isOn: $options.custom.autocomplete)
            Text("Xóa phần gợi ý đang được chọn trước khi thay chữ. Không áp dụng trong cửa sổ dòng lệnh.")
                .font(.caption).foregroundStyle(.secondary)
        }
        Section("Tra cứu dấu Telex và VNI") { Reference() }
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
        Section("Tùy chọn") {
            Toggle("Nhớ Việt / Anh theo ứng dụng", isOn: $custom.remember)
            Toggle("Tự loại trừ trò chơi", isOn: $custom.detectGames)
                .help("Nhận diện qua danh mục Games của macOS hoặc đường dẫn cài Steam.")
            Text("Luôn Việt và Luôn Anh ưu tiên hơn quy tắc tự loại trừ trò chơi, máy ảo, trình mô phỏng và ứng dụng điều khiển từ xa. Loại trừ tắt cả gõ tắt và phím chuyển trong ứng dụng đó.")
                .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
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
        Section("Tùy chọn") {
            Toggle("Gõ tắt", isOn: $custom.expand)
            Toggle("Cả khi tắt tiếng Việt", isOn: $custom.expandEnglish)
                .disabled(!custom.expand)
        }
        Section(editing == nil ? "Thêm từ" : "Chỉnh sửa") {
            TextField("Viết tắt", text: $key).id("macro-editor")
            TextField("Nội dung thay thế", text: $text, axis: .vertical).lineLimit(2...4)
            HStack {
                Text("Dùng 1–32 chữ cái A–Z hoặc số. Tối đa 1.024 đơn vị UTF-16.")
                    .font(.caption).foregroundStyle(.secondary)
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
        guard accept(chord) else { NSSound.beep(); return }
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
                                               characters: event.charactersIgnoringModifiers ?? ""),
                  accept(chord)
            else { NSSound.beep(); return }
        }
        recording = false
        title = current
        window?.makeFirstResponder(nil)
    }
}

private struct Recorder: NSViewRepresentable {
    @Binding var key: KeyChord
    let other: KeyChord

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
        button.accept = { chord in
            guard !other.matches(chord.code, chord.modifiers) else { return false }
            key = chord
            return true
        }
    }
}

@MainActor
struct ShortcutPanel: View {
    @Binding var options: KeyboardPreferences

    var body: some View {
        Section("Tổ hợp phím") {
            HStack {
                Text("Chuyển Việt / Anh")
                Spacer()
                Recorder(key: $options.custom.toggle, other: options.custom.restore)
                    .frame(width: 130)
                Button("Xóa") { options.custom.toggle = .cleared }
                    .disabled(options.custom.toggle == .cleared)
            }
            HStack {
                Toggle("Khôi phục chữ gốc", isOn: $options.escapeRestores)
                Spacer()
                Recorder(key: $options.custom.restore, other: options.custom.toggle)
                    .frame(width: 130).disabled(!options.escapeRestores)
                Button("Esc") { options.custom.restore = .escape }
                    .disabled(!options.escapeRestores || options.custom.restore == .escape)
                    .help("Đặt lại phím khôi phục về Esc")
            }
            Text("Bấm nút rồi nhấn F1–F12 hoặc ⌃, ⌥ hay ⌘ cùng một chữ, số hoặc Space. Esc để hủy ghi phím. Hãy tránh phím hệ thống hoặc tổ hợp ứng dụng đã dùng. Có thể chỉ nhấn rồi thả các phím bổ trợ như ⌃⇧ hoặc ⇧⌘.")
                .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            Button("Dùng phím mặc định") {
                var next = options
                next.custom.toggle = .toggle
                next.custom.restore = .escape
                next.escapeRestores = true
                options = next
            }
        }
    }
}
