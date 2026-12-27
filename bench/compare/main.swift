import Foundation

// Semantics of XKey’s committed-text test, independent of any host event tap.
func replay(_ input: String, engine: VNEngine, method: InputMethod) -> String {
    engine.reset()
    var result = ""
    let chars = Array(input + " ")
    for (index, key) in chars.enumerated() {
        if let code = VietnameseData.keyCode(for: key),
           !VNEngine.isWordBreak(character: key, inputMethod: method) {
            _ = engine.processKey(character: key, keyCode: code, isUppercase: key.isUppercase)
            continue
        }
        let prior = engine.getCurrentWord()
        let edit = engine.processWordBreak(character: key)
        var replacement = ""
        for c in edit.newCharacters { replacement += c.unicode(codeTable: .unicode) }
        if replacement.isEmpty {
            result += prior
        } else {
            if replacement.last == key { replacement.removeLast() }
            result += replacement
        }
        if index+1 < chars.count { result.append(key) }
    }
    return result
}

let input = try String(contentsOfFile: CommandLine.arguments[1], encoding: .utf8)
var rows = input.components(separatedBy: "\n")
precondition(rows.removeLast().isEmpty)
let corpus = rows.map{Array($0 + " ")}
let flat = rows.flatMap{Array(($0+" ").utf8)+[UInt8(0)]}
let nkeys = flat.count-rows.count
let word = Array("truowngf ")
let n = 20_000

if CommandLine.arguments.contains("accuracy") {
    let engine = VNEngine()
    let method: InputMethod = CommandLine.arguments.contains("--vni") ? .vni : .telex
    if method == .vni {
        precondition(!CommandLine.arguments.contains("perf"))
        var settings = engine.settings
        settings.inputMethod = method
        engine.updateSettings(settings)
    }
    let results = rows.map { replay($0, engine: engine, method: method) }
    let data = try JSONEncoder().encode(results)
    try data.write(to:URL(fileURLWithPath:"outputs.json"))

}

func time(_ label:String, _ count:Int, _ body:()->UInt32) {
    let begin = ContinuousClock.now
    let sum = body()
    let elapsed = (ContinuousClock.now - begin).components
    let ns = (Double(elapsed.seconds)*1e9 + Double(elapsed.attoseconds)/1e9) / Double(count)
    print("\(label),\(count),\(ns),\(sum)")
}
func xkeyWord() {
    let engine = VNEngine()
    engine.spellCheckVerdictOverride = { _ in true }
    time("xkey-word", n) {
        var sum:UInt32 = 0
        for i in 0..<n {
            let ch = word[i % word.count]
            let r:VNEngine.ProcessResult
            if ch == " " {
                r = engine.processWordBreak(character:ch)
            } else {
                r = engine.processKey(character:ch, keyCode:CGKeyCode(VietnameseData.keyCode(for: ch) ?? 0), isUppercase:false)
            }
            sum = sum &* 33 &+ UInt32(r.backspaceCount + r.newCharacters.count)
        }
        return sum
    }
}
func xkeyCorpus() {
    let engine = VNEngine()
    engine.spellCheckVerdictOverride = { _ in true }
    time("xkey-corpus", nkeys) {
        var sum:UInt32 = 0
        for row in corpus {
            engine.reset()
            for ch in row {
                let r:VNEngine.ProcessResult
                if let kc = VietnameseData.keyCode(for:ch), !VNEngine.isWordBreak(character:ch, inputMethod:.telex) {
                    r = engine.processKey(character:ch, keyCode:kc, isUppercase:ch.isUppercase)
                } else {
                    r = engine.processWordBreak(character:ch)
                }
                sum = sum &* 33 &+ UInt32(r.backspaceCount + r.newCharacters.count)
            }
        }
        return sum
    }
}
struct Event {
    let character: Character
    let keyCode: UInt16?
    let uppercase: Bool

    init(_ key: Character) {
        character = key
        uppercase = key.isUppercase
        if let code = VietnameseData.keyCode(for: key),
           !VNEngine.isWordBreak(character: key, inputMethod: .telex) {
            keyCode = code
        } else {
            keyCode = nil
        }
    }
}

func xkeyPrepared(_ events: [[Event]], overrideSpelling: Bool) {
    let engine = VNEngine()
    if overrideSpelling {
        engine.spellCheckVerdictOverride = { _ in true }
    }
    time(overrideSpelling ? "xkey-prepared-override" : "xkey-prepared", nkeys) {
        var sum: UInt32 = 0
        for row in events {
            engine.reset()
            for event in row {
                let r: VNEngine.ProcessResult
                if let code = event.keyCode {
                    r = engine.processKey(character: event.character, keyCode: code,
                                          isUppercase: event.uppercase)
                } else {
                    r = engine.processWordBreak(character: event.character)
                }
                sum = sum &* 33 &+ UInt32(r.backspaceCount + r.newCharacters.count)
            }
        }
        return sum
    }
}

func skeyWord() { time("skey-word", n) {run_skey_word(UInt32(n))} }
func skeyCorpus() {
    flat.withUnsafeBufferPointer{ptr in
        time("skey-corpus",nkeys) {run_skey_corpus(ptr.baseAddress,UInt32(ptr.count))}
    }
}
if CommandLine.arguments.contains("perf") {
    let events = corpus.map { $0.map(Event.init) }
    print("name,nkeys,ns_per_key,checksum")
    for i in 0..<5 {
        if i % 2 == 0 {
            xkeyWord()
            skeyWord()
        } else {
            skeyWord()
            xkeyWord()
        }
    }
    for i in 0..<5 {
        if i % 2 == 0 {
            xkeyCorpus()
            xkeyPrepared(events, overrideSpelling: true)
            skeyCorpus()
            xkeyPrepared(events, overrideSpelling: false)
        } else {
            xkeyPrepared(events, overrideSpelling: false)
            skeyCorpus()
            xkeyPrepared(events, overrideSpelling: true)
            xkeyCorpus()
        }
    }
}
