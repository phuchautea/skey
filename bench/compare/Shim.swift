import Foundation
typealias CGKeyCode = UInt16
final class SharedSettings {
    static let shared = SharedSettings()
    var modernStyle = false
    var spellCheckEnabled = false
    var restoreIfWrongSpelling = true
    var instantRestoreOnWrongSpelling = false
    private var userWords: Set<String> = []
    func isWordInUserDictionary(_ word:String) -> Bool { userWords.contains(word.lowercased().trimmingCharacters(in: .whitespaces)) }
    func updateSmartSwitchLanguage(bundleIdentifier: String, language: Int) -> Data? { fatalError("unexpected write") }
    func getSmartSwitchData() -> Data? { nil }
    func loadPreferences() -> SharedSettings { self }
}
final class AppBehaviorDetector {
    static let shared = AppBehaviorDetector()
    func isInBrowserAddressBar() -> Bool { false }
}
extension FileManager {
    func containerURL(forSecurityApplicationGroupIdentifier identifier: String) -> URL? {
        URL(fileURLWithPath: currentDirectoryPath, isDirectory: true).appendingPathComponent("empty-appgroup", isDirectory: true)
    }
}
final class NSSpellChecker {
    static let shared = NSSpellChecker()
    func checkSpelling(of: String, startingAt: Int, language: String, wrap: Bool, inSpellDocumentWithTag: Int, wordCount: UnsafeMutablePointer<Int>?) -> NSRange { fatalError("No AppleSpell support") }
}
final class DebugLogger {
    static let shared = DebugLogger()
    func log(_ message:String) {}
}
extension Notification.Name {
    static let xkeySettingsDidChange = Notification.Name("XKey.settingsDidChange")
}
class DistributedNotificationCenter {
    static func `default`() -> DistributedNotificationCenter { fatalError("No notifications") }
    func postNotificationName(_ name:Notification.Name, object:String?, userInfo:[AnyHashable:Any]?, deliverImmediately:Bool) { fatalError() }
}
