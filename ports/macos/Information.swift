import SwiftUI

struct StudioInfo: Decodable {
    struct Component: Decodable {
        let title, file: String
        func text() throws -> String {
            try String(contentsOf: resources.appendingPathComponent(file), encoding: .utf8)
        }
    }
    let version, author, motto, about, credits, artwork, source: String
    let build: Int
    let components: [Component]
    let repo, support, hall: URL
    static let current = try! JSONDecoder().decode(StudioInfo.self, from:
        Data(contentsOf: resources.appendingPathComponent("StudioInfo.json")))
}

struct PackageNotes: Decodable {
    let warps: [String:[[Int]]]?
    struct Original: Decodable {
        let title, publisher: String?
        let year: Int?
    }
    let author, version, homepage, artworkLicense: String?
    let credits: [String]?
    let originalGame: Original?
    var text: String {
        var lines = [String]()
        if let author { lines.append("Package by " + author) }
        if let version { lines.append("Package version " + version) }
        if let game = originalGame {
            let details = [game.title, game.publisher, game.year.map(String.init)].compactMap { $0 }
            lines.append("Original game\n" + details.joined(separator: " · "))
        }
        if let credits { lines += credits }
        lines.append("Artwork license\n" + (artworkLicense ?? "No separate terms specified in this package."))
        if let homepage { lines.append(homepage) }
        return lines.joined(separator: "\n\n")
    }
}

enum StudioPage: String, CaseIterable, Identifiable {
    case about = "About A800 Remake Studio"
    case licenses = "Licenses & Third-Party Notices"
    case credits = "Credits"
    var id: String { rawValue }
}

struct Information: View {
    let page: StudioPage
    let info = StudioInfo.current
    @Environment(\.dismiss) private var dismiss
    @State private var selected = 0

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            HStack {
                Text(page.rawValue).font(.title2.bold())
                Spacer()
                Button("Done") { dismiss() }.keyboardShortcut(.cancelAction)
            }
            if page == .licenses {
                Picker("Component", selection: $selected) {
                    ForEach(info.components.indices, id: \.self) { i in
                        Text(info.components[i].title).tag(i)
                    }
                    Text("Game artwork").tag(info.components.count)
                }
                Divider()
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 14) {
                    switch page {
                    case .about:
                        Image(nsImage: NSImage(contentsOf: resources.appendingPathComponent("on-dark.png"))!)
                            .resizable().scaledToFit().frame(width: 290)
                        Text(info.motto).font(.headline).foregroundStyle(.mint)
                        Text("Version \(info.version) · Build \(String(info.build))")
                        Text("Created by " + info.author).bold()
                        Text(info.about)
                        Text("Source archive · " + info.source).foregroundStyle(.secondary)
                    case .credits:
                        Text(info.credits)
                        Link("Sponsors Hall of Fame ↗", destination: info.hall)
                    case .licenses:
                        if selected == info.components.count {
                            Text(info.artwork)
                        } else {
                            let entry = info.components[selected]
                            Text(verbatim: (try? entry.text()) ?? "Cannot read " + entry.file)
                                .font(.system(.body, design: .monospaced))
                        }
                    }
                }.lineSpacing(3).frame(maxWidth: .infinity, alignment: .leading).textSelection(.enabled)
            }.id(selected)
            Divider()
            HStack {
                Link("Visit GitHub ↗", destination: info.repo)
                Spacer()
                Link("♥ Support Development", destination: info.support)
            }
        }.padding(24).frame(width: 620, height: 510).preferredColorScheme(.dark)
    }
}
