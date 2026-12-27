import Foundation

/// Compare numeric stable release tags without trusting any URL from metadata.
enum ReleaseTag {
    static func components(_ text: String) -> [Int]? {
        let version = text.dropFirst(text.hasPrefix("v") ? 1 : 0)
        let parts = version.split(separator: ".", omittingEmptySubsequences: false)
        guard parts.count == 3, parts.allSatisfy({ part in
            (1...6).contains(part.utf8.count) && (part.count == 1 || part.first != "0") &&
            part.utf8.allSatisfy { (48...57).contains($0) }
        }) else { return nil }
        return parts.compactMap { Int($0) }
    }
}

struct ReleaseInfo {
    private struct Response: Decodable {
        struct Asset: Decodable {
            let name: String
            let browser_download_url: String?
            let size: Int?
        }
        let tag_name: String
        let draft: Bool?
        let prerelease: Bool?
        let assets: [Asset]?
    }

    static let metadataLimit = 512 * 1024
    static let installerLimit = 128 * 1024 * 1024
    static let releases = URL(string: "https://github.com/vuhoanglam/skey/releases")!
    let tag: String
    let filename: String
    let package: URL?
    let sums: URL?
    var installable: Bool { package != nil && sums != nil }

    func newer(than installed: String) -> Bool {
        guard tag.hasPrefix("v"), let current = ReleaseTag.components(installed),
              let latest = ReleaseTag.components(tag) else { return false }
        return current.lexicographicallyPrecedes(latest)
    }

    init?(_ data: Data) {
        guard data.count <= Self.metadataLimit,
              let response = try? JSONDecoder().decode(Response.self, from: data),
              response.draft != true, response.prerelease != true,
              ReleaseTag.components(response.tag_name) != nil else { return nil }
        let tag = response.tag_name
        self.tag = tag
        let version = tag.dropFirst(tag.hasPrefix("v") ? 1 : 0)
        let filename = "SKey-\(version)-macOS-universal.pkg"
        self.filename = filename
        var urls = [String: URL]()
        for asset in response.assets ?? [] where asset.name == filename || asset.name == "SHA256SUMS.txt" {
            let limit = asset.name == filename ? Self.installerLimit : Self.metadataLimit
            guard urls[asset.name] == nil, (1...limit).contains(asset.size ?? 1),
                  let text = asset.browser_download_url, let url = Self.githubURL(text),
                  url.lastPathComponent == asset.name,
                  url.host != "github.com" || url.path == "/vuhoanglam/skey/releases/download/\(tag)/\(asset.name)"
            else { return nil }
            urls[asset.name] = url
        }
        package = urls[filename]
        sums = urls["SHA256SUMS.txt"]
    }

    static func githubURL(_ text: String) -> URL? {
        let hosts = ["github.com", "objects.githubusercontent.com",
                     "release-assets.githubusercontent.com", "api.github.com"]
        guard text.utf8.count <= 16384, text.utf8.allSatisfy({ (33...126).contains($0) }),
              !text.contains("\\"), let parts = URLComponents(string: text),
              parts.scheme == "https", let host = parts.host, hosts.contains(host),
              text.hasPrefix("https://\(host)/"), parts.fragment == nil,
              parts.percentEncodedPath.count > 1, !parts.percentEncodedPath.contains("%"),
              !parts.percentEncodedPath.contains("//"),
              !parts.percentEncodedPath.split(separator: "/").contains(where: { $0 == "." || $0 == ".." })
        else { return nil }
        return parts.url
    }

    func expectedSHA256(_ data: Data) -> String? {
        guard data.count <= Self.metadataLimit, let text = String(data: data, encoding: .utf8) else { return nil }
        var result: String?
        for line in text.split(whereSeparator: \.isNewline) {
            let tail = line.dropFirst(64)
            guard tail == "  \(filename)" || tail == " *\(filename)" else { continue }
            let hex = line.prefix(64)
            guard result == nil, hex.utf8.count == 64, hex.allSatisfy(\.isHexDigit) else { return nil }
            result = hex.lowercased()
        }
        return result
    }
}
