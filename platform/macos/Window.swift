import AppKit
import ServiceManagement
import SwiftUI

enum SettingsSection: String, CaseIterable, Identifiable {
    case general = "Chung"
    case rules = "Kiểu gõ & Quy tắc"
    case apps = "Ứng dụng"
    case macros = "Gõ tắt (Macro)"
    case shortcuts = "Phím tắt"
    case about = "Cập nhật & Giới thiệu"

    var id: Self { self }
    var symbol: String {
        switch self {
        case .general: return "gearshape.fill"
        case .rules: return "keyboard"
        case .apps: return "square.grid.2x2.fill"
        case .macros: return "text.badge.plus"
        case .shortcuts: return "command"
        case .about: return "info.circle.fill"
        }
    }
}

@MainActor
func makeSettingsWindow(agent: Agent) -> NSWindow {
    let controller = NSHostingController(rootView: SettingsContent(agent: agent))
    controller.sizingOptions = []
    let window = NSWindow(contentViewController: controller)
    window.styleMask = [.titled, .closable, .miniaturizable, .resizable]
    window.title = "SKey"
    window.isReleasedWhenClosed = false
    window.contentMinSize = NSSize(width: 790, height: 480)
    window.setContentSize(NSSize(width: 850, height: 560))
    window.center()
    window.setFrameAutosaveName("SKey.Settings")
    return window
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
        Toggle("Mở SKey khi đăng nhập", isOn: Binding(
            get: { status == .enabled || status == .requiresApproval }, set: { setEnabled($0) }))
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
private struct SettingsContent: View {
    @ObservedObject var agent: Agent
    @ObservedObject private var updater = Updater.shared

    var body: some View {
        HStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Image(nsImage: NSApp.applicationIconImage)
                        .resizable().interpolation(.high).antialiased(true)
                        .frame(width: 42, height: 42)
                    Text("SKey").font(.title2.bold())
                }.padding(.horizontal, 16).padding(.top, 20)
                List(selection: Binding<SettingsSection?>(
                    get: { agent.section }, set: { if let page = $0 { agent.section = page } })) {
                    ForEach(SettingsSection.allCases) { page in
                        Label(page.rawValue, systemImage: page.symbol)
                            .padding(.vertical, 6).tag(page)
                    }
                }.listStyle(.sidebar)
            }.frame(width: 224).background(.thinMaterial)
            Divider()
            VStack(alignment: .leading, spacing: 0) {
                Text(agent.section.rawValue).font(.title2.bold()).padding([.horizontal, .top], 22)
                ScrollViewReader { scroll in
                    Form { detail(scroll) }
                        .formStyle(.grouped)
                        .scrollContentBackground(.hidden)
                        .id(agent.section)
                }
            }
        }
        .alert("Không thể đọc hoặc lưu tùy chọn", isPresented: $agent.saveError) {
            Button("Đóng") {}
        } message: {
            Text("Kiểm tra tệp và quyền truy cập Application Support/SKey. Tùy chọn mới chỉ có hiệu lực trong phiên này.")
        }
    }

    @ViewBuilder private func detail(_ scroll: ScrollViewProxy) -> some View {
        switch agent.section {
        case .general:
            Section("Bộ gõ") {
                Toggle("Gõ Tiếng Việt mặc định", isOn: $agent.options.enabled)
                LoginItem()
                if !agent.trusted {
                    Button("Cấp quyền Accessibility…", action: agent.requestTrust)
                } else if !agent.running {
                    Button("Thử bật lại bộ gõ", action: agent.checkTrust)
                }
                Text("Dùng bàn phím ABC. Bấm biểu tượng V/E trên thanh menu để đổi nhanh chế độ cho ứng dụng hiện tại.")
                    .font(.callout).foregroundStyle(.secondary)
            }
            Section("Giao diện") {
                Picker("Chủ đề", selection: $agent.options.appearance) {
                    Text("Hệ thống").tag(0)
                    Text("Sáng").tag(1)
                    Text("Tối").tag(2)
                }.pickerStyle(.segmented)
            }
        case .rules:
            RulesPanel(options: $agent.options)
        case .apps:
            AppsPanel(custom: $agent.options.custom)
        case .macros:
            MacroPanel(custom: $agent.options.custom, scroll: scroll)
        case .shortcuts:
            ShortcutPanel(options: $agent.options)
        case .about:
            Section("SKey \(Updater.version)") {
                Text("Bộ gõ tiếng Việt cho macOS · Telex và VNI")
                Link("Trang phát hành", destination: ReleaseInfo.releases)
            }
            Section("Phiên bản") {
                Toggle("Tự động kiểm tra cập nhật", isOn: $agent.options.autoUpdate)
                Button("Kiểm tra cập nhật…", action: updater.checkManually).disabled(updater.checking)
                if !updater.status.isEmpty { Text(updater.status).foregroundStyle(.secondary) }
                if let release = updater.available, release.installable {
                    Button(updater.installing ? "Đang tải…" : "Cập nhật SKey \(release.tag)…") {
                        updater.install(release)
                    }.buttonStyle(.borderedProminent).disabled(updater.installing)
                }
                Text("Tự động kiểm tra bản phát hành công khai trên GitHub mỗi ngày.")
                    .font(.caption).foregroundStyle(.secondary)
            }
        }
    }
}
