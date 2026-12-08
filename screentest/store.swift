// Screen test: a stand-in for the launcher's store. A window with no frame that covers the whole screen (dark blue
// here, so pictures tell it from a game's black window), which after a few seconds opens a console app with a game
// and waits for it to close. It writes down which app is in front as that happens.
//
// store <how> <console app> <game file> <log file>      how = open | direct
import Cocoa

let args = CommandLine.arguments
let how = args.count > 1 ? args[1] : "open"
let consoleApp = args.count > 2 ? args[2] : ""
let game = args.count > 3 ? args[3] : ""
let logPath = args.count > 4 ? args[4] : "/tmp/store.log"
let start = Date()

func say(_ line: String) {
    let text = String(format: "%6.2f store %@\n", Date().timeIntervalSince(start), line)
    if let handle = FileHandle(forWritingAtPath: logPath) {
        handle.seekToEndOfFile()
        handle.write(text.data(using: .utf8)!)
        handle.closeFile()
    } else {
        FileManager.default.createFile(atPath: logPath, contents: text.data(using: .utf8))
    }
}

class Blue: NSView {
    override func draw(_ dirty: NSRect) {
        NSColor(calibratedRed: 0.05, green: 0.15, blue: 0.55, alpha: 1).setFill()
        bounds.fill()
        let words = "STORE WINDOW" as NSString
        words.draw(at: NSPoint(x: 60, y: bounds.height / 2),
                   withAttributes: [.font: NSFont.boldSystemFont(ofSize: 64), .foregroundColor: NSColor.white])
    }
}

class Delegate: NSObject, NSApplicationDelegate {
    var window: NSWindow!

    func applicationDidFinishLaunching(_ note: Notification) {
        let screen = NSScreen.main!
        window = NSWindow(contentRect: screen.frame, styleMask: [.borderless], backing: .buffered, defer: false)
        window.contentView = Blue(frame: screen.frame)
        window.setFrame(screen.frame, display: true)
        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        say("up how=\(how) screen=\(screen.frame) visible=\(screen.visibleFrame) window=\(window.frame)")

        let center = NSWorkspace.shared.notificationCenter
        for (name, word) in [(NSWorkspace.didActivateApplicationNotification, "in-front"),
                             (NSWorkspace.didLaunchApplicationNotification, "launched"),
                             (NSWorkspace.didTerminateApplicationNotification, "ended")] {
            center.addObserver(forName: name, object: nil, queue: .main) { note in
                let app = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication
                say("\(word) name=\(app?.localizedName ?? "?") id=\(app?.bundleIdentifier ?? "?") policy=\(app?.activationPolicy.rawValue ?? -1)")
            }
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 5) { self.play() }
    }

    func play() {
        let task = Process()
        var env = ProcessInfo.processInfo.environment
        if how == "direct" {
            task.executableURL = URL(fileURLWithPath: consoleApp + "/Contents/MacOS/launcher")
            env["KONSOLE_PLAY"] = game
        } else {
            task.executableURL = URL(fileURLWithPath: "/usr/bin/open")
            task.arguments = ["-W", consoleApp, "--env", "KONSOLE_PLAY=" + game]
        }
        task.environment = env
        task.terminationHandler = { done in
            DispatchQueue.main.async {
                say("console closed code=\(done.terminationStatus) store-active=\(NSApp.isActive)")
                DispatchQueue.main.asyncAfter(deadline: .now() + 4) {
                    say("leaving store-active=\(NSApp.isActive)")
                    NSApp.terminate(nil)
                }
            }
        }
        say("opening the console")
        do { try task.run() } catch { say("could not start: \(error)") }
    }
}

let app = NSApplication.shared
let delegate = Delegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()
