import AppKit
import SwiftUI

enum SettingsSection: String, CaseIterable, Identifiable {
    case typing = "Bảng điều khiển"
    case macros = "Gõ tắt"
    case apps = "Ứng dụng"
    case about = "Giới thiệu"

    var id: Self { self }
    var symbol: String {
        switch self {
        case .typing: return "keyboard"
        case .apps: return "square.grid.2x2.fill"
        case .macros: return "bolt.fill"
        case .about: return "info.circle.fill"
        }
    }
}

@MainActor
func makeSettingsWindow(agent: Agent) -> NSWindow {
    let controller = NSHostingController(rootView: SettingsContent(agent: agent))
    controller.sizingOptions = []
    let window = NSWindow(contentViewController: controller)
    window.styleMask = [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView]
    window.titlebarAppearsTransparent = true
    window.titleVisibility = .hidden
    window.isOpaque = false
    window.backgroundColor = .clear
    window.isMovableByWindowBackground = true
    window.title = "SKey"
    window.isReleasedWhenClosed = false
    window.contentMinSize = NSSize(width: 790, height: 480)
    window.setContentSize(NSSize(width: 850, height: 560))
    window.center()
    window.setFrameAutosaveName("SKey.Settings")
    return window
}

@MainActor
private struct SettingsContent: View {
    @ObservedObject var agent: Agent
    @ObservedObject private var updater = Updater.shared
    @Environment(\.accessibilityReduceTransparency) private var opaque
    @State private var reference = false

    private var sidebar: some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack(spacing: 9) {
                Image(nsImage: NSApp.applicationIconImage)
                    .resizable().frame(width: 38, height: 38)
                Text("SKey").font(.title2.bold())
                Text(Updater.version).foregroundStyle(.secondary)
            }.padding(.horizontal, 16)
            List(selection: Binding<SettingsSection?>(
                get: { agent.section }, set: { if let page = $0 { agent.section = page } })) {
                ForEach(SettingsSection.allCases) { page in
                    Label(page.rawValue, systemImage: page.symbol).padding(.vertical, 6).tag(page)
                }
            }.listStyle(.sidebar).scrollContentBackground(.hidden)
            Picker("Chủ đề", selection: $agent.options.appearance) {
                Label("Hệ thống", systemImage: "display").tag(0)
                Label("Sáng", systemImage: "sun.max").tag(1)
                Label("Tối", systemImage: "moon").tag(2)
            }
            .pickerStyle(.segmented).labelStyle(.iconOnly).labelsHidden()
            .help("Chủ đề: theo hệ thống, sáng hoặc tối.")
            .padding([.horizontal, .bottom], 18)
        }
        .frame(width: 208)
        .padding(.top, 36)
        .background {
            if opaque { Color(nsColor: .windowBackgroundColor) }
            else { Glass() }
        }
    }

    private var heading: some View {
        HStack {
            Text(agent.section.rawValue).font(.title2.bold())
            Spacer()
            if agent.section == .typing {
                if !agent.trusted {
                    Button("Cấp quyền Accessibility…", action: agent.requestTrust)
                } else if !agent.running {
                    Button("Thử bật lại bộ gõ", action: agent.checkTrust)
                }
                Button { reference.toggle() } label: {
                    Label("Tra cứu dấu Telex và VNI", systemImage: "questionmark.circle")
                }
                .labelStyle(.iconOnly).buttonStyle(.borderless).font(.title3)
                .help("Tra cứu dấu Telex và VNI")
                .popover(isPresented: $reference) { Reference().frame(width: 450).padding(12) }
            }
        }
        .frame(height: 38)
        .padding(.horizontal, 22).padding(.top, 36)
    }

    var body: some View {
        HStack(spacing: 0) {
            sidebar
                .overlay(alignment: .trailing) { Divider() }
            VStack(alignment: .leading, spacing: 0) {
                heading
                ScrollViewReader { scroll in
                    detail(scroll)
                        .formStyle(.grouped)
                        .scrollContentBackground(.hidden)
                        .id(agent.section)
                }
            }
            .background {
                if opaque { Color(nsColor: .controlBackgroundColor) }
                else { Glass().overlay(Color(nsColor: .windowBackgroundColor).opacity(0.28)) }
            }
        }
        .ignoresSafeArea()
        .alert("Không thể đọc hoặc lưu tùy chọn", isPresented: $agent.saveError) {
            Button("Đóng") {}
        } message: {
            Text("Kiểm tra tệp và quyền truy cập Application Support/SKey. Tùy chọn mới chỉ có hiệu lực trong phiên này.")
        }
    }

    @ViewBuilder private func detail(_ scroll: ScrollViewProxy) -> some View {
        switch agent.section {
        case .typing:
            ScrollView {
                TypingPanel(options: $agent.options).padding(.horizontal, 22).padding(.vertical, 16)
            }
        case .apps:
            Form { AppsPanel(custom: $agent.options.custom) }
        case .macros:
            Form { MacroPanel(custom: $agent.options.custom, scroll: scroll) }
        case .about:
            Form { about }
        }
    }

    @ViewBuilder private var about: some View {
        Section("SKey \(Updater.version)") {
            Text("Bộ gõ tiếng Việt cho Windows và macOS · Telex và VNI")
            LabeledContent("Tác giả") {
                Link("Vu Hoang Lam · vhlam.com", destination: URL(string: "https://vhlam.com")!)
            }
            Link("Trang phát hành", destination: ReleaseInfo.releases)
        }
        Section("Phiên bản") {
            Toggle("Tự động kiểm tra cập nhật", isOn: $agent.options.autoUpdate)
                .help("Kiểm tra phiên bản trên GitHub mỗi ngày.")
            Button("Kiểm tra cập nhật…", action: updater.checkManually).disabled(updater.checking)
            if !updater.status.isEmpty { Text(updater.status).foregroundStyle(.secondary) }
            if let release = updater.available, release.installable {
                Button(updater.installing ? "Đang tải…" : "Cập nhật SKey \(release.tag)…") {
                    updater.install(release)
                }.buttonStyle(.borderedProminent).disabled(updater.installing)
            }
        }
    }
}
