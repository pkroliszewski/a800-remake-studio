import SwiftUI
import CryptoKit
import UniformTypeIdentifiers

let fm = FileManager.default
let resources = Bundle.main.resourceURL!
let home = fm.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("A800 Remake Studio")
let version = Bundle.main.object(forInfoDictionaryKey:"CFBundleShortVersionString") as? String ?? "0.0.0"
func digest(_ data: Data) -> String {
    SHA256.hash(data:data).map { String(format:"%02x",$0) }.joined()
}
enum Failure: LocalizedError {
    case damaged, mismatch
    var errorDescription: String? {
        switch self {
        case .damaged: return "Invalid or damaged A8RS package."
        case .mismatch: return "Please scan the folder containing the matching cartridge."
        }
    }
}
func require(_ condition: Bool) throws {
    if !condition { throw Failure.damaged }
}
struct Pack: Decodable {
    let metadata: PackageNotes?
    var artworkTitle: String {
        let name = metadata?.originalGame?.title?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
        return "Artwork for " + (name.isEmpty ? title : name)
    }
    var details: String {
        let notes = metadata?.text ?? "No credits supplied with this package."
        return "You must provide your own ROM. No game ROM is included.\n\n" + notes + "\n\nRenderer · " + renderer + "\nCartridge SHA-256\n" + sha256
    }
    struct Part: Decodable { let slot,sha256:String; let size:Int }
    let id,title,renderer,sha256:String
    let cartType:Int
    let gains:[Int]
    let files:[Part]

    static func read(_ url:URL, into dir:URL? = nil) throws -> Pack {
        let size = try url.resourceValues(forKeys:[.fileSizeKey]).fileSize ?? 0
        try require((13...134217728).contains(size))
        let data = try Data(contentsOf:url)
        try require(data.count == size && data.starts(with:[65,56,82,83,1,0,0,0]))
        let length = data[8..<12].reversed().reduce(0){ $0*256+Int($1) }
        var offset = 12+length
        try require((1...16384).contains(length) && offset <= size)
        let m = try JSONDecoder().decode(Pack.self,from:data[12..<offset])
        try require(m.id.range(of:"^[a-z0-9][a-z0-9._-]{0,63}$",options:.regularExpression) != nil &&
            m.sha256.range(of:"^[a-f0-9]{64}$",options:.regularExpression) != nil &&
            m.sha256.count == 64 && (1...255).contains(m.cartType) &&
            (1...96).contains(m.title.count) && m.title.rangeOfCharacter(from:.controlCharacters) == nil)
        let scene = m.renderer == "scene4"
        try require((scene || m.renderer == "bands4") && m.gains.count == (scene ? 0 : 2)
            && m.gains.allSatisfy{ (0...256).contains($0) })
        var slots = scene ? ["SCENE"] : ["PLAN","FIELD","STYLE","POSES","PATTERNS","ATLAS","TEXTURE","BARRIER","SECONDARY","GALLERY","DEEP"]
        if m.files.count == slots.count+1 { slots.append("VIEW") }
        try require(m.files.map{$0.slot} == slots)
        for f in m.files {
            try require(f.size > 0 && f.size <= size-offset)
            let blob = data[offset..<offset+f.size]
            try require(digest(blob) == f.sha256)
            if let dir { try blob.write(to:dir.appendingPathComponent(f.slot),options:.atomic) }
            offset += f.size
        }
        try require(offset == size)
        return m
    }

    static func scan(_ folder:URL, hashes:Set<String>) -> [String:URL] {
        var found = [String:URL]()
        let keys:[URLResourceKey] = [.isRegularFileKey,.isSymbolicLinkKey,.fileSizeKey]
        guard let paths = fm.enumerator(at:folder,includingPropertiesForKeys:keys,options:[.skipsHiddenFiles,.skipsPackageDescendants]) else { return found }
        for case let file as URL in paths {
            guard let info = try? file.resourceValues(forKeys:Set(keys)), info.isRegularFile == true,
                  info.isSymbolicLink == false, let size = info.fileSize, size > 0, size <= 33554432,
                  let bytes = try? Data(contentsOf:file) else { continue }
            let key = digest(bytes)
            if hashes.contains(key) { found[key]=file }
            if found.count == hashes.count { break }
        }
        return found
    }

    static func launch(_ file:URL, rom:URL, verify:Bool = false) throws -> Process {
        let dir = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at:dir,withIntermediateDirectories:true)
        var started = false
        defer { if !started { try? fm.removeItem(at:dir) } }
        let m = try read(file,into:dir)
        let bytes = try Data(contentsOf:rom)
        guard digest(bytes) == m.sha256 else { throw Failure.mismatch }
        let cart = dir.appendingPathComponent("cart.rom")
        try bytes.write(to:cart,options:.atomic)
        let profile = verify ? dir : home
        var env = ProcessInfo.processInfo.environment.filter{ !$0.key.hasPrefix("ARS_") }
        func path(_ name:String) -> String { dir.appendingPathComponent(name).path }
        for f in m.files { env["ARS_"+f.slot]=path(f.slot) }
        var args = ["-config",profile.appendingPathComponent("atari800.cfg").path,"-autosave-config","-xl","-antic2","-antic2-scale","4","-cart-type",String(m.cartType)]
        if m.renderer == "scene4" { env["ARS_CART"]=cart.path }
        else {
            env["ARS_GAIN_A"]=String(m.gains[0])
            env["ARS_GAIN_B"]=String(m.gains[1])
            args += ["-antic2-art",path("FIELD"),path("TEXTURE"),cart.path,"-antic2-mine",path("BARRIER"),path("ATLAS"),"-antic2-gallery",path("GALLERY"),"-antic2-deep",path("DEEP"),"-antic2-miner",path("SECONDARY"),"-antic2-pack",path("PATTERNS"),cart.path]
        }
        if verify {
            env["SDL_VIDEODRIVER"]="dummy"
            env["SDL_AUDIODRIVER"]="dummy"
            env["HOME"]=dir.path
            args += ["-windowed","-nosound","-antic2-test"]
        } else {
            func selected(_ name:String) -> String? {
                let url = home.appendingPathComponent(name)
                env["ARS_PREF_"+name.uppercased()]=url.path
                return (try? String(contentsOf:url))?.trimmingCharacters(in:.whitespacesAndNewlines)
            }
            if selected("overlays") == "on" { env["ARS_RECORD_UI"]="1" }
            if selected("display") == "8bit" { env["ARS_START_8BIT"]="1" }
            args.append(selected("fullscreen") == "on" ? "-fullscreen" : "-windowed")
            env["ARS_STUDIO_PROFILE"]="1"
            env["ARS_LOGO"]=resources.appendingPathComponent("on-dark.png").path
            let states=home.appendingPathComponent("states").appendingPathComponent(m.sha256)
            try fm.createDirectory(at:states,withIntermediateDirectories:true)
            env["ARS_STATES"]=states.path
            if let warps=m.metadata?.warps {
                env["ARS_WARPS"]=String(decoding:try JSONEncoder().encode(warps),as:UTF8.self)
            }
            env["ARS_ROM_NAME"]=rom.lastPathComponent
            let movies=fm.urls(for:.moviesDirectory,in:.userDomainMask)[0].appendingPathComponent("A800 Remake Studio/recordings")
            try fm.createDirectory(at:movies,withIntermediateDirectories:true)
            env["ARS_RECORDINGS"]=movies.path
        }
        let child=Process()
        child.executableURL=Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent("atari800")
        child.arguments=args+["-horiz-area","336","-vert-area","240","-cart",cart.path,"-xl-rev","altirra","-basic-rev","altirra","-pal"]
        child.environment=env
        child.currentDirectoryURL=profile
        child.terminationHandler={ _ in try? fm.removeItem(at:dir) }
        try child.run()
        started=true
        return child
    }
}
