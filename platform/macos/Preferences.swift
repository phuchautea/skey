import Foundation
#if os(macOS)
import Darwin
#else
import Glibc
#endif

enum AppMode: String, Codable, CaseIterable {
    case automatic = "Mặc định"
    case vietnamese = "Luôn Việt"
    case english = "Luôn Anh"
    case exclude = "Loại trừ"
}

struct AppIdentity: Equatable {
    var id = ""
    var isGame = false

    static func game(category: String?, path: String?) -> Bool {
        if let category, category.hasPrefix("public.app-category."),
           category == "public.app-category.games" || category.hasSuffix("-games") {
            return true
        }
        return path?.lowercased().contains("/steamapps/common/") == true
    }
}

/// Physical key code + normalized modifier bits.
struct KeyChord: Codable, Equatable {
    static let control: UInt8 = 1, option: UInt8 = 2, shift: UInt8 = 4, command: UInt8 = 8
    var code: UInt16
    var modifiers: UInt8
    var label: String

    static let toggle = KeyChord(code: 49, modifiers: control | shift, label: "Space")
    static let escape = KeyChord(code: 53, modifiers: 0, label: "Esc")

    static let modifiersOnly: UInt16 = .max - 1
    static let cleared = KeyChord(code: .max, modifiers: 0, label: "Không đặt")
    private static let functionKeys: [UInt16] = [122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111]

    static func capture(code: UInt16, modifiers: UInt8, characters: String) -> Self? {
        if code == modifiersOnly, modifiers < 16, modifiers.nonzeroBitCount >= 2 {
            return Self(code: code, modifiers: modifiers, label: "")
        }
        if let index = functionKeys.firstIndex(of: code) {
            return Self(code: code, modifiers: modifiers, label: "F\(index + 1)")
        }
        let label = code == 49 ? "Space" : characters.uppercased()
        guard modifiers & (control | option | command) != 0,
              code == 49 || (label.utf8.count == 1 && label.unicodeScalars.allSatisfy { MacroFile.isKey($0.value) })
        else { return nil }
        return Self(code: code, modifiers: modifiers, label: label)
    }

    var valid: Bool {
        (code <= 127 || code == Self.modifiersOnly) && modifiers < 16 &&
            Self.capture(code: code, modifiers: modifiers, characters: label) == self
    }

    func matches(_ key: UInt16, _ flags: UInt8) -> Bool {
        code != .max && key == code && flags == modifiers
    }

    var title: String {
        if modifiers == 0 { return label }
        return [(Self.control, "⌃"), (Self.option, "⌥"), (Self.shift, "⇧"), (Self.command, "⌘")]
            .compactMap { modifiers & $0.0 == 0 ? nil : $0.1 }.joined() + (label.isEmpty ? "" : " " + label)
    }
}

struct Customization: Codable, Equatable {
    var toggle = KeyChord.toggle
    var restore = KeyChord.escape
    var remember = false
    var detectGames = true
    var modes: [String: AppMode] = [:]
    var remembered: [String: Bool] = [:]
    var simple = 0
    // Keep both persisted keys in sync behind one writable preference.
    private var spell = false
    private var restoreInvalid = false
    var spelling: Bool {
        get { spell }
        set { spell = newValue; restoreInvalid = newValue }
    }
    var freeTone = true
    var fjwz = false
    var autocomplete = true
    var expand = false
    var expandEnglish = false
    var macros: [String: String] = [:]
}

/// Per-user configuration. Only explicit settings, app IDs and user-defined
/// abbreviations are stored. Composition history never enters this snapshot.
struct KeyboardPreferences: Codable, Equatable {
    var method = UInt8(SK_TELEX)
    var enabled = true
    var autoUpdate = true
    var escapeRestores = true
    var appearance = 0 // system, light, dark
    var modern = false
    var custom = Customization()

    static let methods = [
        "Telex (w → ư, tw → tư)",
        "VNI",
        "Simple Telex 1 (w → w, tw → tw)",
        "Simple Telex 2 (w → w, tw → tư)"
    ]

    var methodIndex: Int {
        get {
            if method == UInt8(SK_VNI) { return 1 }
            return custom.simple == 0 ? 0 : custom.simple + 1
        }
        set {
            guard Self.methods.indices.contains(newValue) else { return }
            method = UInt8(newValue == 1 ? SK_VNI : SK_TELEX)
            custom.simple = newValue < 2 ? 0 : newValue - 1
        }
    }

    // Preserve the on-disk chord + enabled flag, including disabled legacy shortcuts.
    var restoreKey: KeyChord {
        get { escapeRestores ? custom.restore : .cleared }
        set {
            escapeRestores = newValue != .cleared
            custom.restore = escapeRestores ? newValue : .escape
        }
    }

    var rules: UInt8 {
        var bits = 0
        if method == UInt8(SK_TELEX) {
            if custom.simple == 1 { bits |= SK_SIMPLE1 }
            if custom.simple == 2 { bits |= SK_SIMPLE2 }
        }
        if !custom.spelling { bits |= SK_NO_SPELL | SK_NO_RESTORE }
        if !custom.freeTone { bits |= SK_STRICT }
        if custom.fjwz { bits |= SK_FJWZ }
        return UInt8(bits)
    }

    func mode(in app: AppIdentity) -> AppMode {
        if let rule = custom.modes[app.id], rule != .automatic { return rule }
        if AppQuirks.passthrough.contains(app.id.lowercased()) { return .exclude }
        if custom.detectGames && app.isGame { return .exclude }
        return .automatic
    }

    func resolved(in app: AppIdentity) -> Self {
        var effective = self
        switch mode(in: app) {
        case .automatic:
            if custom.remember, !app.id.isEmpty {
                effective.enabled = custom.remembered[app.id] ?? enabled
            }
        case .vietnamese: effective.enabled = true
        case .english: effective.enabled = false
        case .exclude:
            effective.enabled = false
            effective.custom.expand = false
        }
        return effective
    }

    mutating func toggle(in app: AppIdentity) {
        guard mode(in: app) == .automatic else { return }
        let on = !resolved(in: app).enabled
        if custom.remember, !app.id.isEmpty {
            custom.remembered[app.id] = on
        } else { enabled = on }
    }

    static var location: URL {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("SKey", isDirectory: true)
            .appendingPathComponent("settings.json")
    }

    fileprivate func validate() throws {
        guard method == UInt8(SK_TELEX) || method == UInt8(SK_VNI),
              (0...2).contains(appearance), (0...2).contains(custom.simple),
              custom.toggle == .cleared || custom.toggle.valid,
              custom.restore == .escape || custom.restore.valid,
              !custom.toggle.matches(custom.restore.code, custom.restore.modifiers),
              custom.macros.count <= MacroFile.maxEntries,
              custom.macros.allSatisfy({ MacroFile.valid(key: $0.key, value: $0.value) })
        else { throw CocoaError(.fileReadCorruptFile) }
    }

    fileprivate var settingsOnly: Self {
        var copy = self
        copy.custom.remembered = [:]
        return copy
    }
}

// Missing fields are schema additions. A present but malformed field must
// fail the load rather than silently discarding user data on the next save.
private extension KeyedDecodingContainer {
    func field<T: Decodable>(_ key: Key, default value: T) throws -> T {
        guard contains(key) else { return value }
        return try decode(T.self, forKey: key)
    }
}

extension KeyboardPreferences {
    init(from decoder: Decoder) throws {
        let values = try decoder.container(keyedBy: CodingKeys.self)
        method = try values.field(.method, default: method)
        enabled = try values.field(.enabled, default: enabled)
        autoUpdate = try values.field(.autoUpdate, default: autoUpdate)
        escapeRestores = try values.field(.escapeRestores, default: escapeRestores)
        appearance = try values.field(.appearance, default: appearance)
        modern = try values.field(.modern, default: modern)
        if values.contains(.custom) {
            custom = try values.decode(Customization.self, forKey: .custom)
        } else {
            // Files predating customization implicitly enabled both spelling rules.
            custom.spelling = true
        }
    }
}

extension Customization {
    init(from decoder: Decoder) throws {
        let values = try decoder.container(keyedBy: CodingKeys.self)
        toggle = try values.field(.toggle, default: toggle)
        restore = try values.field(.restore, default: restore)
        remember = try values.field(.remember, default: remember)
        detectGames = try values.field(.detectGames, default: detectGames)
        modes = try values.field(.modes, default: modes)
        remembered = try values.field(.remembered, default: remembered)
        simple = try values.field(.simple, default: simple)
        let check = try values.field(.spell, default: true)
        let restoreWords = try values.field(.restoreInvalid, default: true)
        spelling = check && restoreWords
        freeTone = try values.field(.freeTone, default: freeTone)
        fjwz = try values.field(.fjwz, default: fjwz)
        autocomplete = try values.field(.autocomplete, default: autocomplete)
        expand = try values.field(.expand, default: expand)
        expandEnglish = try values.field(.expandEnglish, default: expandEnglish)
        macros = try values.field(.macros, default: macros)
    }
}

private struct FileStamp: Equatable {
    let seconds: Int
    let nanos: Int
    let size: Int64
    let inode: UInt64

    init?(_ url: URL) throws {
        var info = stat()
        guard lstat(url.path, &info) == 0 else {
            if errno == ENOENT { return nil }
            throw CocoaError(.fileReadUnknown)
        }
        guard info.st_mode & mode_t(S_IFMT) == mode_t(S_IFREG) else {
            throw CocoaError(.fileReadUnknown)
        }
        #if os(macOS)
        let modified = info.st_mtimespec
        #else
        let modified = info.st_mtim
        #endif
        seconds = Int(modified.tv_sec)
        nanos = Int(modified.tv_nsec)
        size = Int64(info.st_size)
        inode = UInt64(info.st_ino)
    }
}

// Reject stale writes if a settings file was replaced outside the app.
final class PreferenceStore {
    private struct Stamp: Equatable {
        let settings: FileStamp?
        let languages: FileStamp?
    }

    private let file: URL
    private let languages: URL
    private var loaded: Stamp?
    private var value = KeyboardPreferences()

    init(file: URL = KeyboardPreferences.location) {
        self.file = file
        languages = file.deletingLastPathComponent().appendingPathComponent("languages.json")
    }

    private func stamp() throws -> Stamp {
        try Stamp(settings: FileStamp(file), languages: FileStamp(languages))
    }

    private func coordinate(writing: Bool, _ access: @escaping () throws -> Void) throws {
        #if os(macOS)
        let folder = file.deletingLastPathComponent()
        let coordinator = NSFileCoordinator(filePresenter: nil)
        var error: NSError?
        var result: Result<Void, Error>?
        let perform: (URL) -> Void = { url in
            guard url.resolvingSymlinksInPath().path == folder.resolvingSymlinksInPath().path else { return }
            result = Result { try access() }
        }
        if writing {
            coordinator.coordinate(writingItemAt: folder, options: [], error: &error, byAccessor: perform)
        } else {
            coordinator.coordinate(readingItemAt: folder, options: [], error: &error, byAccessor: perform)
        }
        if let error { throw error }
        guard let result else { throw CocoaError(.fileReadUnknown) }
        try result.get()
        #else
        try access()
        #endif
    }

    func load() throws -> KeyboardPreferences {
        do {
            let current = try stamp()
            if current == loaded { return value }
            if current.settings == nil && current.languages == nil {
                value = KeyboardPreferences()
                loaded = current
            } else {
                try coordinate(writing: false) { [self] in
                    let next = try stamp()
                    let decoder = JSONDecoder()
                    var prefs = KeyboardPreferences()
                    if next.settings != nil {
                        if let loaded, next.settings == loaded.settings, next.languages != nil {
                            prefs = value
                        } else {
                            prefs = try decoder.decode(KeyboardPreferences.self, from: Data(contentsOf: file))
                            try prefs.validate()
                        }
                    }
                    if next.languages != nil {
                        prefs.custom.remembered = try decoder.decode([String: Bool].self,
                                                                   from: Data(contentsOf: languages))
                    }
                    value = prefs
                    loaded = next
                }
            }
            return value
        } catch {
            loaded = nil
            throw error
        }
    }

    func save(_ next: KeyboardPreferences) throws {
        guard let baseline = loaded else { throw CocoaError(.fileWriteNoPermission) }
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(),
                                                withIntermediateDirectories: true)
        try coordinate(writing: true) { [self] in
            guard try stamp() == baseline else { throw CocoaError(.fileWriteFileExists) }
            let settingsChanged = next.settingsOnly != value.settingsOnly
            if settingsChanged { try next.validate() }
            // Migrate inline remembered choices before removing them from settings.
            let remembered = next.custom.remembered
            if remembered != value.custom.remembered ||
                (settingsChanged && baseline.languages == nil && !remembered.isEmpty) {
                try JSONEncoder().encode(remembered).write(to: languages, options: .atomic)
            }
            if settingsChanged {
                try JSONEncoder().encode(next.settingsOnly).write(to: file, options: .atomic)
            }
            loaded = try stamp()
            value = next
        }
    }
}

#if os(macOS)
import AppKit

extension KeyChord {
    static func flags(_ event: NSEvent) -> UInt8 {
        let f = event.modifierFlags
        var result: UInt8 = 0
        if f.contains(.control) { result |= control }
        if f.contains(.option) { result |= option }
        if f.contains(.shift) { result |= shift }
        if f.contains(.command) { result |= command }
        return result
    }
}
#endif
