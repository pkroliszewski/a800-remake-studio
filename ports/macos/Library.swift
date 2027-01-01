import SwiftUI
import UniformTypeIdentifiers

let library = home.appendingPathComponent("Packages")
func list(_ folder:URL) -> [URL] {
    ((try? fm.contentsOfDirectory(at:folder,includingPropertiesForKeys:nil)) ?? [])
        .filter{$0.pathExtension == "a8rs"}.sorted{$0.path < $1.path}
}
func isImport(_ file: URL, in folder: URL = library) -> Bool {
    file.pathExtension == "a8rs" &&
    file.deletingLastPathComponent().standardizedFileURL.path == folder.standardizedFileURL.path
}

func bundledCopy(of file: URL, in folder: URL = resources) -> Bool {
    list(folder).contains { fm.contentsEqual(atPath: file.path, andPath: $0.path) }
}

func removeImport(_ file: URL, from folder: URL = library,
                  move: (URL) throws -> Void = { try fm.trashItem(at: $0, resultingItemURL: nil) }) throws {
    try require(isImport(file, in: folder))
    try move(file)
}

struct Library: View {
    @Binding var page: StudioPage?
    @Binding var checkUpdates: Bool
    @State private var details: Int?
    @State var games = [(URL, Pack)]()
    @State var roms = UserDefaults.standard.dictionary(forKey:"ROMs") as? [String:String] ?? [:]
    @State var status = "Scan a local folder to match your cartridges."
    @State var busy = false
    func reload() {
        games=[]
        for file in list(resources)+list(library) {
            do { games.append((file,try Pack.read(file))) }
            catch { status = "Cannot read "+file.lastPathComponent }
        }
    }
    func confirmRemoval(_ file: URL, title: String) {
        let alert = NSAlert()
        alert.messageText = "Remove the imported copy of “" + title + "”?"
        alert.informativeText = file.lastPathComponent + " will move to the Trash. Your ROM and any built-in copy will stay in place."
        alert.addButton(withTitle: "Cancel")
        alert.addButton(withTitle: "Move to Trash").hasDestructiveAction = true
        guard alert.runModal() == .alertSecondButtonReturn else { return }
        do {
            try removeImport(file)
            details = nil
            status = "Moved " + file.lastPathComponent + " to the Trash."
            reload()
        } catch { status = error.localizedDescription }
    }
    func select(_ folder:Bool) {
        let dialog=NSOpenPanel()
        dialog.canChooseDirectories=folder
        dialog.canChooseFiles = !folder
        if !folder { dialog.allowedContentTypes=[UTType(filenameExtension:"a8rs")!] }
        guard dialog.runModal() == .OK, let url=dialog.url else { return }
        if !folder {
            do {
                let m=try Pack.read(url)
                if bundledCopy(of: url) {
                    status = m.artworkTitle + " is already built in."
                    return
                }
                try Data(contentsOf:url).write(to:library.appendingPathComponent(m.id+".a8rs"),options:.atomic)
                status="Imported "+m.artworkTitle
                reload()
            } catch { status=error.localizedDescription }
            return
        }
        let hashes=Set(games.map{$0.1.sha256})
        status="Scanning locally…"
        busy=true
        Task {
            let found=await Task.detached { Pack.scan(url,hashes:hashes) }.value
            for (hash,path) in found { roms[hash]=path.path }
            UserDefaults.standard.set(roms,forKey:"ROMs")
            status="Matched cartridges · "+String(found.count)
            busy=false
        }
    }
    func play(_ url:URL,_ path:String) {
        do {
            let child=try Pack.launch(url,rom:URL(fileURLWithPath:path))
            busy=true
            status="Playing…"
            Task {
                let result = await Task.detached { child.waitUntilExit(); return child.terminationStatus }.value
                status=result==0 ? "Ready" : "Player exited with code "+String(result)
                busy=false
            }
        } catch { status=error.localizedDescription }
    }
    func updates() async {
        struct Release:Decodable { let tag_name:String }
        status="Checking GitHub Releases…"
        do {
            let url=URL(string:"https://api.github.com/repos/pkroliszewski/a800-remake-studio/releases/latest")!
            let (bytes,response)=try await URLSession.shared.data(for:URLRequest(url:url,timeoutInterval:10))
            let code=(response as? HTTPURLResponse)?.statusCode
            if code==404 { status="No public release available"; return }
            guard code==200 else { status="Release service unavailable"; return }
            let tag=try JSONDecoder().decode(Release.self,from:bytes).tag_name
            guard tag.range(of:"^v?[0-9]+[.][0-9]+[.][0-9]+$",options:.regularExpression) != nil else {
                status="Unknown release format"; return
            }
            let latest=String(tag.drop(while:{$0=="v"}))
            status=version.compare(latest,options:.numeric) == .orderedAscending ? "Update available · "+latest : "Up to date"
        } catch { status=error.localizedDescription }
    }
    var body: some View {
        VStack(alignment:.leading,spacing:18) {
            HStack {
                Image(nsImage:NSImage(contentsOf:resources.appendingPathComponent("on-dark.png"))!)
                    .resizable().scaledToFit().frame(width:250,height:70)
                Spacer()
                Text("v"+version).foregroundStyle(.secondary)
                Menu("Studio") {
                    ForEach(StudioPage.allCases) { item in
                        Button(item.rawValue) { page=item }
                    }
                    Divider()
                    Link("Visit GitHub",destination:StudioInfo.current.repo)
                    Link("♥ Support Development",destination:StudioInfo.current.support)
                }.fixedSize()
            }
            HStack {
                Button("Scan ROM folder…"){ select(true) }.buttonStyle(.borderedProminent)
                Button("Import .a8rs…"){ select(false) }
                Spacer()
                if busy { ProgressView().controlSize(.small) }
            }
            ScrollView {
                ForEach(games.indices,id:\.self) { i in
                    let (file,game)=games[i]
                    let path=roms[game.sha256] ?? ""
                    let found = !path.isEmpty && fm.fileExists(atPath:path)
                    HStack {
                        VStack(alignment:.leading,spacing:6) {
                            Text(game.artworkTitle).font(.title3.bold())
                            if game.artworkTitle != "Artwork for " + game.title {
                                Text(game.title).font(.caption)
                            }
                            Text(isImport(file) ? "Imported" : "Built-in")
                                .font(.caption.weight(.medium)).foregroundStyle(.teal)
                            Text(found ? URL(fileURLWithPath:path).lastPathComponent : "You must provide your own ROM.")
                                .font(.caption).foregroundStyle(.secondary)
                        }
                        Spacer()
                        if isImport(file) {
                            Button(role: .destructive) { confirmRemoval(file, title: game.artworkTitle) } label: {
                                Image(systemName: "trash")
                            }
                            .help("Remove imported package")
                            .accessibilityLabel("Remove imported copy of " + game.artworkTitle)
                        }
                        Button { details=i } label: { Image(systemName:"info.circle") }
                            .help("Package information")
                            .popover(isPresented:Binding(get:{ details==i },set:{ if !$0 { details=nil } })) {
                                ScrollView {
                                    Text(game.artworkTitle).font(.headline)
                                    Text(verbatim:game.details).textSelection(.enabled)
                                        .frame(maxWidth:.infinity,alignment:.leading).padding()
                                }.padding().frame(width:350,height:320)
                            }
                        Button("Play"){ play(file,path) }.disabled(!found)
                    }.padding().background(.white.opacity(0.06),in:RoundedRectangle(cornerRadius:12))
                }
            }
            Text(status).foregroundStyle(.secondary)
            Divider()
            HStack {
                Button("Check for updates"){ Task { await updates() } }
                Spacer()
                Link("GitHub releases ↗",destination:URL(string:"https://github.com/pkroliszewski/a800-remake-studio/releases")!)
            }
        }.disabled(busy).padding(28).frame(minWidth:530,minHeight:470)
         .background(Color(red:0.055,green:0.105,blue:0.16)).preferredColorScheme(.dark)
         .onAppear { reload() }
         .sheet(item:$page) { Information(page:$0) }
         .onChange(of:checkUpdates) { _,_ in Task { await updates() } }
    }
}
@main struct Studio: App {
    @State private var page: StudioPage?
    @State private var checkUpdates=false
    init() {
        if CommandLine.arguments.count==3 && CommandLine.arguments[1]=="--verify" {
            do {
                let info=StudioInfo.current
                try require(info.version==version && String(info.build)==Bundle.main.object(forInfoDictionaryKey:"CFBundleVersion") as? String)
                for entry in info.components {
                    let text=try entry.text()
                    try require(!text.isEmpty)
                }
                print("Verified offline component texts",info.components.count)
                for file in list(resources) {
                    let m=try Pack.read(file)
                    let matches=Pack.scan(URL(fileURLWithPath:CommandLine.arguments[2]),hashes:[m.sha256])
                    guard let rom=matches[m.sha256] else { throw Failure.mismatch }
                    let child=try Pack.launch(file,rom:rom,verify:true)
                    child.waitUntilExit()
                    try require(child.terminationStatus==0)
                    print("Verified",m.artworkTitle)
                }
                exit(0)
            } catch { print(error); exit(1) }
        }
        try? fm.createDirectory(at:library,withIntermediateDirectories:true)
    }
    var body:some Scene {
        Window("A800 Remake Studio",id:"library"){
            Library(page:$page,checkUpdates:$checkUpdates)
        }.commands {
            CommandGroup(replacing:.appInfo) {
                Button(StudioPage.about.rawValue) { page = .about }
                Button("Check for Updates…") { checkUpdates.toggle() }
                Divider()
                Button(StudioPage.licenses.rawValue) { page = .licenses }
                Button(StudioPage.credits.rawValue) { page = .credits }
                Divider()
                Link("Visit GitHub",destination:StudioInfo.current.repo)
                Link("♥ Support Development",destination:StudioInfo.current.support)
            }
        }
    }
}
