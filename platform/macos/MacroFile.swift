import Foundation

enum MacroFile {
    static let maxEntries = 4096
    static let maxBytes = 16 * 1024 * 1024

    struct Problem: LocalizedError {
        let message: String
        init(_ message: String) { self.message = message }
        var errorDescription: String? { message }
    }

    static func isKey(_ code: UInt32) -> Bool {
        (48...57).contains(code) || (97...122).contains(code | 32)
    }

    static func valid(key: String, value: String) -> Bool {
        (1...Int(SK_CAPACITY)).contains(key.utf8.count) && key.unicodeScalars.allSatisfy { isKey($0.value) }
            && (1...1024).contains(value.utf16.count) && !value.utf8.contains(0)
    }

    /// Merge atomically. Reject an entire malformed import; last valid entry wins.
    static func imported(_ data: Data, into original: [String: String]) throws -> [String: String] {
        guard data.count <= maxBytes else { throw Problem("Tệp vượt quá 16 MB.") }
        let utf16 = data.starts(with: [0xff, 0xfe]) || data.starts(with: [0xfe, 0xff])
        guard var text = String(data: data, encoding: utf16 ? .utf16 : .utf8) else {
            throw Problem("Dùng UTF-8 hoặc UTF-16 có BOM.")
        }
        if text.first == "\u{FEFF}" { text.removeFirst() }
        var merged = original
        var found = false
        let lines = text.split(omittingEmptySubsequences: false, whereSeparator: \.isNewline)
        for (i, raw) in lines.enumerated() {
            let line = raw.drop(while: { $0 == " " || $0 == "\t" })
            guard !line.isEmpty, !line.hasPrefix("#"), !line.hasPrefix(";"),
                  !line.hasPrefix("[") || !line.hasSuffix("]") else { continue }
            let problem = Problem("Dòng \(i + 1) không hợp lệ. Dùng dạng bt:Biết rồi.")
            guard let cut = line.firstIndex(where: { $0 == ":" || $0 == "=" || $0 == "\t" }) else {
                throw problem
            }
            let key = line[..<cut].trimmingCharacters(in: .whitespaces)
            var value = ""
            var escaping = false
            for c in line[line.index(after: cut)...] {
                if escaping {
                    if c == "n" { value.append("\n") }
                    else {
                        if c != "\\" { value.append("\\") }
                        value.append(c)
                    }
                    escaping = false
                } else if c == "\\" { escaping = true }
                else { value.append(c) }
            }
            if escaping { value.append("\\") }
            guard valid(key: key, value: value) else { throw problem }
            merged[key.lowercased()] = value
            guard merged.count <= maxEntries else { throw Problem("Bảng gõ tắt vượt quá \(maxEntries) mục.") }
            found = true
        }
        guard found else { throw Problem("Không có mục gõ tắt nào trong tệp.") }
        return merged
    }

    static func exported(_ macros: [String: String]) -> Data {
        let text = macros.keys.sorted().map { key -> String in
            let value = macros[key]!.replacingOccurrences(of: "\\", with: "\\\\")
                .replacingOccurrences(of: "\n", with: "\\n")
            return "\(key):\(value)\n"
        }.joined()
        return Data(text.utf8)
    }
}
