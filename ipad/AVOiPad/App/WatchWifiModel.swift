import SwiftUI
import Observation
import UIKit

// Replaces windows/AVO.Windows/ViewModels/MainViewModel.Usb.cs («Reloj USB»): iPadOS has no access to USB serial ports, so
// the trainings are downloaded over the watch's own Wi-Fi (firmware CHEST ≥ 3.7.4, protocol
// firmware/chest/V3_7_4_WIFI/PROTOCOLO_WIFI.md), like Android 2.3-wifi: authenticated Bluetooth link → WIFI_SYNC(start) →
// the iPad joins AVO_CHEST_XXXX → resumable HTTP download with SHA-256 check → Wi-Fi off. Each verified training is packed as
// an AVO-TRAINING-1 .avo (AvoPackageWriter, same as the Windows USB download) and imported into the library.
// When Wi-Fi is not available (firmware without it, blocked by WifiBootGuard after a reboot, refused, the iPad did not join)
// or fails, the same trainings are downloaded over the authenticated Bluetooth link with READ_FILE + FILE_SHA256
// (Core/BleDownload.swift, like Android ResilientDownload), into the same P00n.avr folders, and imported the same way.

/// A training listed by the watch.
struct WatchTrainingRow: Identifiable {
    var id: String
    var ready: Bool
    var segments: Int
    var size: Int64
    var startRtcMs: Int64
    var activeMs: Int64
    var etag: String
    var downloaded: Bool = false
    var selected: Bool = false
    /// Download state of this training (Android names: Descargando · 45 %, Verificando…, Entrenamiento guardado ✓…).
    var state: String = ""
    var stateOk: Bool = true
    /// 0…1 while downloading, nil otherwise.
    var progress: Double? = nil

    var startDate: Date? {
        (startRtcMs > 946_684_800_000 && startRtcMs < 4_102_444_800_000) ? AvoTime.fromUnixMs(Double(startRtcMs)) : nil
    }
    var dateText: String { startDate.map { AvoTime.text($0) } ?? "Sin fecha" }
    var sizeText: String {
        if size < 1024 * 1024 { return AvoFormat.f(Double(size) / 1024.0, 0) + " KB" }
        return AvoFormat.f(Double(size) / (1024.0 * 1024.0), 1) + " MB"
    }
    var durationText: String { activeMs > 0 ? TimeText.clock(Double(activeMs) / 1000.0) : "—" }
    var readyText: String { ready ? "Cerrado" : "Sesión abierta" }
}

/// Entry of the index of trainings downloaded from a watch (same fields as Windows WatchLibraryEntry, indice_reloj.json).
struct WatchDownloadEntry {
    var device: String
    var id: String
    var etag: String
    var size: Int64
    var sha256: String
    var package: String
    var downloadedAt: Date

    func json() -> [String: Any] {
        return ["Device": device, "Id": id, "Etag": etag, "Size": NSNumber(value: size), "Sha256": sha256, "Package": package,
                "DownloadedAt": StableJson.date(downloadedAt)]
    }
    static func from(_ o: [String: Any]) -> WatchDownloadEntry? {
        guard let id = AvoJSON.string(o, "Id"), let pkg = AvoJSON.string(o, "Package") else { return nil }
        let date: Date = AvoJSON.string(o, "DownloadedAt").flatMap { StableJson.parseDate($0) } ?? Date()
        return WatchDownloadEntry(device: AvoJSON.string(o, "Device") ?? "", id: id, etag: AvoJSON.string(o, "Etag") ?? "",
                                  size: Int64(AvoJSON.number(o, "Size") ?? 0), sha256: AvoJSON.string(o, "Sha256") ?? "",
                                  package: pkg, downloadedAt: date)
    }
}

/// State shared with the download callbacks (they run off the main thread). Every access holds the lock.
final class WatchWifiShared {
    private let lock = NSLock()
    let folder: String
    private let indexPath: String
    private var entries: [WatchDownloadEntry] = []
    private var remote: [String: RemoteTraining] = [:]
    private var imports: [String] = []
    private var seen: [RemoteTraining] = []
    private var device: String = ""
    private var firmware: String = ""

    init(folder: String) {
        self.folder = folder
        self.indexPath = AvoFiles.join(folder, "indice_reloj.json")
        if let d = AvoFiles.read(indexPath), let any = try? JSONSerialization.jsonObject(with: d), let arr = any as? [Any] {
            entries = arr.compactMap { ($0 as? [String: Any]).flatMap { WatchDownloadEntry.from($0) } }
        }
    }

    func setWatch(device: String, firmware: String) { lock.lock(); self.device = device; self.firmware = firmware; lock.unlock() }
    func setRemote(_ list: [RemoteTraining]) {
        lock.lock()
        for t in list { remote[t.id] = t }
        lock.unlock()
    }
    func noteSeen(_ t: RemoteTraining) { lock.lock(); seen.append(t); remote[t.id] = t; lock.unlock() }
    func takeSeen() -> [RemoteTraining] { lock.lock(); defer { lock.unlock() }; let s = seen; seen = []; return s }
    func takeImports() -> [String] { lock.lock(); defer { lock.unlock() }; let s = imports; imports = []; return s }

    /// The package of this training if it is still on disk.
    func downloaded(_ id: String) -> WatchDownloadEntry? {
        lock.lock(); defer { lock.unlock() }
        return entries.first { $0.id == id && (device.isEmpty || $0.device.caseInsensitiveCompare(device) == .orderedSame)
            && AvoFiles.exists(AvoFiles.join(folder, $0.package)) }
    }

    /// Sink of the coordinator: packs the verified P00n.avr folder as .avo, records it and queues it for import.
    func packageVerified(id: String, dir: String, sha: String, bytes: Int64, source: String = "wifi-ipad") throws {
        lock.lock()
        let dev = device, fw = firmware
        let t: RemoteTraining? = remote[id]
        lock.unlock()
        let segs: [String] = WifiDownloader.segFiles(dir)
        if segs.isEmpty { throw WifiIoError("No hay segmentos descargados de \(id)") }
        let name: String = AvoPackageWriter.packageName(device: dev.isEmpty ? "reloj" : dev, id: id)
        let target: String = AvoFiles.join(folder, name)
        let meta = AvoPackageWriter.Meta(sessionId: id, sha256: sha, watchDevice: dev, watchFirmware: fw,
                                         startRtcMs: t?.startRtcMs ?? 0, activeMs: t?.activeMs ?? 0, source: source)
        try AvoPackageWriter.write(target: target, meta: meta, segments: segs)
        let e = WatchDownloadEntry(device: dev, id: id, etag: t?.etag ?? "", size: bytes, sha256: sha, package: name, downloadedAt: Date())
        lock.lock()
        entries.removeAll { $0.id == id && $0.device.caseInsensitiveCompare(dev) == .orderedSame }
        entries.append(e)
        let all: [[String: Any]] = entries.map { $0.json() }
        imports.append(target)
        lock.unlock()
        let data = (try? JSONSerialization.data(withJSONObject: all, options: [.prettyPrinted, .withoutEscapingSlashes])) ?? Data("[]".utf8)
        try? StableJson.writeAtomic(data, to: indexPath)
        try? FileManager.default.removeItem(atPath: dir)     // the verified copy now lives in the .avo
    }
}


@Observable
final class WatchWifiModel {
    @ObservationIgnored unowned let app: AppModel
    @ObservationIgnored private var conn: IosWatchConnection? = nil
    @ObservationIgnored private var manager: WifiSyncManager? = nil
    /// Bluetooth download (READ_FILE) when Wi-Fi is unsupported, blocked or fails (Core/BleDownload.swift).
    @ObservationIgnored private var ble: BleTrainingSync? = nil
    @ObservationIgnored let shared: WatchWifiShared
    /// Each connect() gets a number: late progress messages of an earlier/finished attempt are ignored.
    @ObservationIgnored private var connectGen: Int = 0
    @ObservationIgnored private var cancelRequested = false

    var connected: Bool = false
    /// Connected device is the BACK V5 helmet (chest + back in one ESP32-S3, firmware 5.x) rather than the Waveshare chest.
    var isCasco: Bool = false
    /// Girth link reported live in TELEMETRY v2 (girthPresent at offset 78, girthLost u32 at 79; Android Messages.kt
    /// TelemetryV2). nil until a telemetry arrives. The current firmware does not say WHICH girth (only present/lost).
    var girthPresent: Bool? = nil
    var girthLost: Int64? = nil
    /// Back (GNSS RTK) battery from TELEMETRY v2 (`backBatteryMv` at offset 49, `backStatusValid` at 52; same layout as
    /// Android core Messages.kt). nil until a valid telemetry arrives.
    var backBatteryMv: Int? = nil
    var connecting: Bool = false
    var busy: Bool = false
    /// The Bluetooth link dropped during the current download pass (linkLost reconnects on its own).
    @ObservationIgnored private var lostDuringPass: Bool = false
    var watchText: String = "Sin conectar"
    var supportsWifi: Bool = false
    /// Wi-Fi blocked by WifiBootGuard for this firmware (the watch rebooted when turning it on).
    var wifiBlocked: Bool = false
    /// Why the last Wi-Fi attempt with this watch failed (nil = not tried yet or it worked). Shown instead of «WI-FI DISPONIBLE».
    var wifiFailure: String? = nil
    var unsupportedText: String = ""
    var status: String = "Conecta con el reloj por Bluetooth para ver sus entrenamientos."
    var statusOk: Bool = true
    var phase: String = ""
    /// Transport of the running/last transfer: "Wi-Fi", "Bluetooth" or "".
    var transport: String = ""
    var overall: WifiSyncProgress = WifiSyncProgress()
    var rows: [WatchTrainingRow] = []
    var listed: Bool = false
    var confirm: GeoConfirm? = nil
    @ObservationIgnored private var confirmCont: CheckedContinuation<Bool, Never>? = nil

    static let bleBusyText = "Descargando por Bluetooth (más lento)…"

    init(app: AppModel) {
        self.app = app
        self.shared = WatchWifiShared(folder: AvoFiles.join(app.paths.root, "reloj"))
    }

    /// GET_STATUS over the open link («Equipo conectado»: battery and modules). nil when not connected or unreadable.
    func readStatus() async -> WatchStatusFull? {
        guard let c = conn else { return nil }
        guard let p = try? await c.client.requestOk(.getStatus, timeoutMs: 4000) else { return nil }
        return WatchStatusFull.decode(p)
    }

    // ---------------------------------------------------------------- contract
    func sessionChanged() { refreshDownloaded() }
    func pageShown() { refreshDownloaded() }

    private var downloadDir: String { AvoFiles.join(shared.folder, "descargas") }

    func refreshDownloaded() {
        let loaded = Set<String>(app.sessions.map { $0.id })
        var r = rows
        for i in r.indices { r[i].downloaded = shared.downloaded(r[i].id) != nil || loaded.contains(r[i].id) }
        rows = r
    }

    var selectedCount: Int { rows.filter { $0.selected && $0.ready }.count }
    /// Wi-Fi or, failing that, Bluetooth: any authorized connection can download.
    var canDownload: Bool { connected && !busy }

    /// Text under «Volver a intentar el Wi-Fi».
    var retryWifiNote: String {
        let fw = conn?.info.firmware ?? "3.7.6"
        return "Solo si el reloj NO se reinició: si se reinicia al activar el Wi-Fi, el firmware \(fw) tiene un fallo y conviene descargar por Bluetooth"
    }

    // ---------------------------------------------------------------- confirmation
    @MainActor
    func ask(_ title: String, _ message: String, _ okLabel: String) async -> Bool {
        if let c = confirmCont { confirmCont = nil; c.resume(returning: false) }
        return await withCheckedContinuation { (c: CheckedContinuation<Bool, Never>) in
            self.confirmCont = c
            self.confirm = GeoConfirm(title: title, message: message, okLabel: okLabel)
        }
    }

    func answer(_ yes: Bool) {
        let c = confirmCont
        confirmCont = nil
        confirm = nil
        c?.resume(returning: yes)
    }

    // ---------------------------------------------------------------- Bluetooth
    private func setStatus(_ text: String, ok: Bool) {
        status = text
        statusOk = ok
        app.status = text
    }

    // ---------------------------------------------------------------- search (like Android «Buscar chalecos»)
    /// Devices found by «Buscar dispositivos», strongest first (live while scanning).
    var found: [BleWatchFound] = []
    var scanning: Bool = false
    /// The scan ran at least once (to tell «nothing found» from «not searched yet»).
    var scanned: Bool = false
    var scanError: String? = nil
    @ObservationIgnored private var scanTask: Task<Void, Never>? = nil
    static let scanSeconds: TimeInterval = 10

    /// Watch remembered by this iPad (the one «Conectar por Bluetooth» uses first).
    var rememberedId: UUID? = IosWatchConnection.rememberedIdentifier

    /// «Buscar dispositivos»: lists every AVO chest/helmet advertising the AVO service for scanSeconds.
    @MainActor
    func startScan() {
        if scanning || connecting { return }
        scanning = true
        scanned = true
        scanError = nil
        found = []
        scanTask = Task { @MainActor [weak self] in
            do {
                let r = try await IosBleCentral.shared.scan(duration: WatchWifiModel.scanSeconds, onUpdate: { (list: [BleWatchFound]) in
                    Task { @MainActor in
                        guard let self = self, self.scanning else { return }
                        self.found = list
                    }
                })
                self?.found = r
            } catch is CancellationError {
                // «Parar»: keep what was found
            } catch {
                self?.scanError = error.localizedDescription
            }
            self?.scanning = false
            self?.scanTask = nil
        }
    }

    @MainActor
    func stopScan() {
        scanTask?.cancel()
    }

    /// Tap on a found device: stop searching and connect to that one (it becomes the remembered device).
    @MainActor
    func connect(to w: BleWatchFound) async {
        if scanning {
            scanTask?.cancel()
            await scanTask?.value
        }
        await connect(target: w)
    }

    /// «Olvidar»: the next «Conectar por Bluetooth» searches again instead of going to this device.
    func forgetRemembered() {
        IosWatchConnection.rememberedIdentifier = nil
        rememberedId = nil
        setStatus("Dispositivo olvidado. Pulsa «Buscar dispositivos» para elegir otro.", ok: true)
    }

    /// Firmware 5.x = casco BACK V5 (AVO_FW_NAME «AVO-CASCO», AVO_FW_VERSION «5.0.0»); 3.x = pecho Waveshare.
    static func isCascoFirmware(_ fw: String) -> Bool {
        let major = Int(fw.split(separator: ".").first.map { String($0.filter(\.isNumber)) } ?? "") ?? 0
        return major >= 5
    }

    /// TELEMETRY v2 girth fields: girthPresent u8 at 78 and girthLost u32 LE at 79 (payload ≥ 83 bytes).
    static func girthFromTelemetry(_ p: [UInt8]) -> (present: Bool, lost: Int64)? {
        guard p.count >= 83 else { return nil }
        let lost = Int64(p[79]) | Int64(p[80]) << 8 | Int64(p[81]) << 16 | Int64(p[82]) << 24
        return (p[78] != 0, lost)
    }

    /// RSSI colour band of Android BleScanner: > −70 dBm good, > −85 fair, otherwise weak (0 = already connected to iOS).
    static func signalLevel(_ rssi: Int) -> Int { rssi == 0 || rssi > -70 ? 2 : rssi > -85 ? 1 : 0 }

    @MainActor
    func connect(target picked: BleWatchFound? = nil) async {
        if connecting || busy { return }
        disconnect()
        connecting = true
        statusOk = true
        connectGen += 1
        let gen = connectGen
        // progress of this attempt only (the hop to the main actor may land after connect() finished)
        let report: (String) -> Void = { [weak self] (m: String) in
            Task { @MainActor in
                guard let self = self, self.connectGen == gen, self.connecting else { return }
                self.status = m
                self.app.status = m
            }
        }
        do {
            var target: BleWatchFound? = picked
            if target == nil {
                target = try await WatchPicker.pick(progress: report, ask: { [weak self] (t: String, m: String, ok: String) async -> Bool in
                    guard let self = self else { return false }
                    return await self.ask(t, m, ok)
                })
            } else if let p = picked {
                report("Conectando con \(p.name)…")
            }
            guard let w = target else {
                connecting = false
                setStatus("Conexión cancelada.", ok: true)
                return
            }
            let c = try await IosWatchConnection.open(target: w, clientName: WatchPicker.clientName, progress: report)
            let client = c.client
            client.unsolicited = { [weak self] (m: BleMessage) in
                guard m.type == MsgType.telemetry.rawValue, m.payload.count >= 83 else { return }
                let p = m.payload
                let mv: Int = Int(p[49]) | Int(p[50]) << 8
                let valid: Bool = p[52] != 0
                let g = WatchWifiModel.girthFromTelemetry(p)
                Task { @MainActor in
                    self?.backBatteryMv = valid && mv > 0 ? mv : nil
                    self?.girthPresent = g?.present
                    self?.girthLost = g?.lost
                }
            }
            c.transport.onDisconnected = { [weak self, weak client] in
                client?.onDisconnected()
                Task { @MainActor in self?.linkLost() }
            }
            conn = c
            wifiFailure = nil
            shared.setWatch(device: c.info.deviceId, firmware: c.info.firmware)
            let log = app.log
            let sharedRef = shared
            manager = WifiSyncManager(client: { [weak self] in self?.conn?.client },
                                      info: { [weak self] in self?.conn?.info },
                                      isRecording: { false },
                                      trainingsDir: { [weak self] in self?.downloadDir ?? NSTemporaryDirectory() },
                                      sink: { (id: String, dir: String, sha: String, bytes: Int64) async throws -> Void in
                                          try sharedRef.packageVerified(id: id, dir: dir, sha: sha, bytes: bytes, source: "wifi-ipad")
                                      },
                                      log: { (m: String) in log.info("wifi", m) })
            manager?.coordinator.onProgress = { [weak self] (p: WifiSyncProgress) in
                Task { @MainActor in self?.applyProgress(p) }
            }
            let dlDir = downloadDir
            var opts = BleDownloadOptions()
            opts.chunk = BleDownloadOptions.chunkSize(info: c.info, attPayload: c.client.attPayload)
            let b = BleTrainingSync(client: { [weak self] in self?.conn?.client },
                                    dirFor: { (id: String) -> String in AvoFiles.join(dlDir, id) },
                                    sink: { (id: String, dir: String, sha: String, bytes: Int64) async throws -> Void in
                                        try sharedRef.packageVerified(id: id, dir: dir, sha: sha, bytes: bytes, source: "ble-ipad")
                                    },
                                    options: opts,
                                    log: { (m: String) in log.info("ble", m) })
            b.onProgress = { [weak self] (p: WifiSyncProgress) in
                Task { @MainActor in self?.applyProgress(p) }
            }
            ble = b
            connected = true
            connecting = false
            isCasco = WatchWifiModel.isCascoFirmware(c.info.firmware)
            rememberedId = IosWatchConnection.rememberedIdentifier
            watchText = "\(w.name) · pecho \(c.info.firmware) · \(c.info.deviceId)"
            refreshWifiState()
            if supportsWifi {
                setStatus("Conectado y autorizado. Pulsa «Ver entrenamientos del reloj» o «Descargar todo».", ok: true)
            } else {
                setStatus("Conectado y autorizado. Sin Wi-Fi: los entrenamientos se descargarán por Bluetooth (más lento).", ok: true)
            }
            app.log.info("wifi", "reloj conectado", ["fw": c.info.firmware, "wifi": supportsWifi, "bloqueado": wifiBlocked] as [String: Any])
        } catch {
            connecting = false
            setStatus(error.localizedDescription, ok: false)
            app.log.warn("wifi", error.localizedDescription, error)
        }
        connecting = false
    }

    /// supportsWifi / wifiBlocked / unsupportedText from the current connection and WifiBootGuard.
    private func refreshWifiState() {
        guard let c = conn, let m = manager else {
            supportsWifi = false
            wifiBlocked = false
            return
        }
        supportsWifi = c.info.supportsWifiSync && m.supported
        wifiBlocked = c.info.supportsWifiSync && m.blockedFirmware == c.info.firmware
        if !c.info.supportsWifiSync {
            unsupportedText = "El reloj tiene el firmware \(c.info.firmware), sin descarga por Wi-Fi (hace falta CHEST 3.7.4 o posterior). Se descarga por Bluetooth, más lento."
        } else if supportsWifi {
            unsupportedText = ""
        } else {
            unsupportedText = (m.unsupportedReason() ?? "Wi-Fi no disponible.") + " Se descarga por Bluetooth, más lento."
        }
    }

    /// The watch refused WIFI_SYNC(start) with code 6: its own Wi-Fi block is on (it rebooted while starting the AP).
    var watchWifiBlocked: Bool {
        guard let f = wifiFailure else { return false }
        return f.contains(BleWifiControl.reasonBlockedAfterReboot)
            || f == WatchWifiModel.refusedText(BleWifiControl.reasonBlockedAfterReboot)
    }

    /// «Reactivar Wi-Fi del reloj»: WIFI_SYNC(5) after confirmation. Does not start the Wi-Fi; the next download tries it.
    @MainActor
    func reenableWatchWifi() async {
        guard let m = manager, conn != nil, !busy else { return }
        let yes = await ask("Reactivar el Wi-Fi del reloj",
                            "El reloj bloqueó su Wi-Fi porque se reinició al encenderlo. Si vuelve a reiniciarse, se bloqueará otra vez y la descarga seguirá por Bluetooth. ¿Reactivarlo?",
                            "Reactivar")
        if !yes { return }
        if await m.control.reenableWatchWifi() {
            wifiFailure = nil
            setStatus("Wi-Fi del reloj reactivado. Pulsa descargar para probarlo.", ok: true)
            app.log.info("wifi", "bloqueo de Wi-Fi del reloj borrado (WIFI_SYNC 5)")
        } else {
            setStatus("El reloj no aceptó reactivar su Wi-Fi. Se seguirá descargando por Bluetooth.", ok: false)
            app.log.warn("wifi", "WIFI_SYNC 5 rechazado o sin respuesta")
        }
    }

    /// «Volver a intentar el Wi-Fi»: clears the WifiBootGuard block (the user says the watch did not reboot).
    func retryWifi() {
        guard let m = manager, conn != nil, !busy else { return }
        m.control.bootGuard.reset()
        refreshWifiState()
        setStatus(supportsWifi ? "Wi-Fi reactivado. " + retryWifiNote + "." : (unsupportedText.isEmpty ? "Wi-Fi no disponible." : unsupportedText),
                  ok: supportsWifi)
        app.log.info("wifi", "bloqueo de Wi-Fi borrado por el usuario")
    }

    func disconnect() {
        manager?.cancel()
        ble?.cancel()
        conn?.close()
        conn = nil
        backBatteryMv = nil
        girthPresent = nil
        girthLost = nil
        isCasco = false
        manager = nil
        ble = nil
        connected = false
        supportsWifi = false
        wifiBlocked = false
        wifiFailure = nil
        watchText = "Sin conectar"
    }

    private func linkLost() {
        if conn == nil { return }
        if busy { lostDuringPass = true }
        conn = nil
        connected = false
        supportsWifi = false
        watchText = "Sin conectar"
        if !busy { setStatus("El reloj se desconectó. Vuelve a conectar para seguir.", ok: false) }
    }

    // ---------------------------------------------------------------- list
    static func refusedText(_ reason: String) -> String {
        switch reason {
        case "grabando": return "El reloj está grabando: termina la sesión en el reloj y vuelve a intentarlo."
        case "batería baja": return "Batería del reloj por debajo del 15 %: ponlo a cargar o cárgalo antes de descargar por Wi-Fi."
        case "sin microSD": return "El reloj no tiene la tarjeta microSD."
        case "ocupado": return "El reloj está ocupado; vuelve a intentarlo en unos segundos."
        case BleWifiControl.reasonBlockedAfterReboot: return "El reloj bloqueó su Wi-Fi porque se reinició al encenderlo. Puedes reactivarlo con «Reactivar Wi-Fi del reloj»."
        case BleWifiControl.reasonLowRam: return "El reloj no tiene memoria libre para el Wi-Fi ahora mismo; vuelve a intentarlo en unos segundos o reinicia el reloj."
        case "pendiente": return "Pendiente: se reanuda en la próxima descarga (lo ya recibido se conserva)."
        default: return reason
        }
    }

    /// Row text of a training left pending: never «Pendiente: Pendiente: …».
    static func pendingText(_ reason: String) -> String {
        let t = refusedText(reason)
        return t.lowercased().hasPrefix("pendiente") ? t : "Pendiente: " + t
    }

    /// Lists the trainings: over Wi-Fi (turns on the watch Wi-Fi, joins it, reads /api/v1/trainings, turns it off) or, when
    /// Wi-Fi is not available or fails, over Bluetooth (LIST_SESSIONS).
    @MainActor
    func readList() async {
        guard connected, conn != nil else { setStatus("Conecta antes con el reloj por Bluetooth.", ok: false); return }
        if busy { return }
        busy = true
        statusOk = true
        var failure: String? = nil
        var recording = false
        var viaBle = !supportsWifi
        if supportsWifi, let m = manager {
            transport = "Wi-Fi"
            phase = WifiSyncState.wifiStarting.texto
            status = "Pidiendo al reloj que active su Wi-Fi…"
            let ctl: BleWifiControl = m.control
            do {
                let r: WifiStartResult = try await ctl.start()
                switch r {
                case .ok(let creds):
                    phase = WifiSyncState.connecting.texto
                    status = "Uniendo el iPad a la red \(creds.ssid)… (la primera vez iOS pide permiso)"
                    let log = app.log
                    let connector = HotspotWifiConnector(log: { (s: String) in log.info("wifi", s) })
                    if let link = await connector.connect(creds) {
                        phase = WifiSyncState.discovering.texto
                        var list: [RemoteTraining] = []
                        do { list = try await link.http.list() } catch { failure = error.localizedDescription }
                        await link.close()
                        await ctl.stop()
                        if conn != nil { ctl.bootGuard.clearAttempt() }
                        if failure == nil { applyList(list) }
                    } else {
                        await ctl.stop()
                        if conn != nil { ctl.bootGuard.clearAttempt() }
                        failure = connector.lastFailure.map { $0.prefix(1).uppercased() + $0.dropFirst() }
                            ?? "El iPad no pudo unirse a la red Wi-Fi del reloj (\(creds.ssid))."
                    }
                case .refused(let reason, _):
                    recording = reason == "grabando"
                    failure = WatchWifiModel.refusedText(reason)
                case .unsupported:
                    failure = unsupportedText.isEmpty ? "El reloj no admite descarga por Wi-Fi." : unsupportedText
                }
            } catch {
                failure = error.localizedDescription
            }
            // Wi-Fi did not work: same list over Bluetooth (not while recording)
            if failure != nil && !recording && conn != nil {
                viaBle = true
            }
            wifiFailure = recording ? nil : failure
        }
        var bleNote = ""
        if viaBle {
            if let f = failure { bleNote = " (lista leída por Bluetooth; el Wi-Fi falló: \(f))" }
            failure = nil
            transport = "Bluetooth"
            phase = "Leyendo la lista del reloj por Bluetooth…"
            status = phase
            if let b = ble {
                do {
                    let list: [WatchSessionEntry] = try await b.list()
                    applyList(list.map { $0.remote })
                } catch {
                    failure = "No se pudo leer la lista por Bluetooth: " + error.localizedDescription
                }
            } else {
                failure = "Conecta antes con el reloj por Bluetooth."
            }
        }
        refreshWifiState()
        phase = ""
        busy = false
        if let f = failure {
            setStatus(f, ok: false)
        } else {
            let ready = rows.filter { $0.ready }.count
            let pending = rows.filter { $0.ready && !$0.downloaded }.count
            setStatus((rows.isEmpty ? "El reloj no tiene entrenamientos." : "\(rows.count) entrenamiento(s) en el reloj · \(ready) cerrados · \(pending) sin descargar") + bleNote,
                      ok: true)
        }
    }

    private func applyList(_ list: [RemoteTraining]) {
        shared.setRemote(list)
        let old: [String: WatchTrainingRow] = Dictionary(rows.map { ($0.id, $0) }, uniquingKeysWith: { a, _ in a })
        let loaded = Set<String>(app.sessions.map { $0.id })
        var out: [WatchTrainingRow] = []
        var seenIds = Set<String>()
        for t in list where !seenIds.contains(t.id) {
            seenIds.insert(t.id)
            var r = WatchTrainingRow(id: t.id, ready: t.ready, segments: t.segments, size: t.size, startRtcMs: t.startRtcMs,
                                     activeMs: t.activeMs, etag: t.etag)
            r.downloaded = shared.downloaded(t.id) != nil || loaded.contains(t.id)
            if let o = old[t.id] {
                r.selected = o.selected
                r.state = o.state
                r.stateOk = o.stateOk
            }
            if r.state.isEmpty { r.state = !t.ready ? "Sesión abierta en el reloj" : (r.downloaded ? "Ya descargado" : "Sin descargar") }
            out.append(r)
        }
        rows = out.sorted { $0.startRtcMs > $1.startRtcMs }
        listed = true
    }

    func toggle(_ id: String) {
        guard let i = rows.firstIndex(where: { $0.id == id }) else { return }
        rows[i].selected.toggle()
    }

    func selectAllPending() {
        var r = rows
        for i in r.indices { r[i].selected = r[i].ready && !r[i].downloaded }
        rows = r
    }

    // ---------------------------------------------------------------- download
    private func setRow(_ id: String, _ change: (inout WatchTrainingRow) -> Void) {
        guard let i = rows.firstIndex(where: { $0.id == id }) else { return }
        var r = rows[i]
        change(&r)
        rows[i] = r
    }

    private func applyProgress(_ p: WifiSyncProgress) {
        overall = p
        phase = p.state == .idle || p.state == .cleanup ? "" : p.label
        // the line under the phase must follow the pass (it stayed at «Pidiendo al reloj que active su Wi-Fi…» while downloading)
        if !p.viaBle {
            switch p.state {
            case .connecting: status = "Uniendo el iPad a la red Wi-Fi del reloj…"
            case .discovering: status = "Leyendo la lista del reloj por Wi-Fi…"
            case .downloading: status = "Descargando por Wi-Fi" + (p.speedText.isEmpty ? "…" : " · " + p.speedText)
            case .verifying: status = "Comprobando la huella SHA-256…"
            default: break
            }
        }
        guard let id = p.sessionId else { return }
        setRow(id) { (r: inout WatchTrainingRow) in
            switch p.state {
            case .downloading:
                if p.viaBle {
                    r.state = "Bluetooth · \(p.percent) %" + (p.speedText.isEmpty ? "" : " · " + p.speedText)
                } else {
                    r.state = "Wi-Fi · \(p.percent) %"
                }
                r.progress = p.total > 0 ? Double(p.bytes) / Double(p.total) : 0
                r.stateOk = true
            case .verifying:
                r.state = WifiSyncState.verifying.texto
                r.progress = 1
            case .completed:
                r.state = WifiSyncState.completed.texto + (p.viaBle ? " (Bluetooth)" : " (Wi-Fi)")
                r.progress = nil
                r.downloaded = true
                r.selected = false
            default:
                r.state = p.label
            }
        }
    }

    @MainActor
    func downloadSelected() async {
        let ids: [String] = rows.filter { $0.selected && $0.ready }.map { $0.id }
        if ids.isEmpty { setStatus("Marca antes los entrenamientos que quieres descargar.", ok: false); return }
        await runPass(ids: ids)
    }

    @MainActor
    func downloadAll() async {
        await runPass(ids: nil)
    }

    func cancel() {
        cancelRequested = true
        manager?.cancel()
        ble?.cancel()
        status = "Cancelando… (lo ya recibido se conserva y se reanuda la próxima vez)"
    }

    @MainActor
    private func runPass(ids: [String]?) async {
        guard connected, conn != nil else { setStatus("Conecta antes con el reloj por Bluetooth.", ok: false); return }
        if busy { return }
        busy = true
        cancelRequested = false
        lostDuringPass = false
        statusOk = true
        if let ids = ids {
            for id in ids { setRow(id) { $0.state = "Pendiente"; $0.stateOk = true; $0.progress = nil } }
        }
        let known = Set<String>(rows.filter { $0.downloaded }.map { $0.id })
        let loaded = Set<String>(app.sessions.map { $0.id })
        let sharedRef = shared
        var report: WifiSyncReport? = nil
        var failure: String? = nil
        // 1. Wi-Fi when the watch has it and it is not blocked
        var bleIds: [String] = []
        var bleAll = false
        var wifiProblem: String? = nil
        if supportsWifi, let m = manager {
            transport = "Wi-Fi"
            status = "Pidiendo al reloj que active su Wi-Fi…"
            do {
                if let ids = ids {
                    let pending: [(String, String?)] = ids.map { (id: String) -> (String, String?) in (id, nil) }
                    report = try await m.sync(pending)
                } else {
                    report = try await m.syncAvailable { (t: RemoteTraining) -> String?? in
                        sharedRef.noteSeen(t)
                        if known.contains(t.id) || loaded.contains(t.id) || sharedRef.downloaded(t.id) != nil { return nil }
                        let download: String?? = .some(nil)
                        return download
                    }
                }
            } catch {
                failure = error.localizedDescription
            }
            if let rep = report, !rep.skipped, !cancelRequested {
                if rep.wifiUnavailable {
                    wifiProblem = "no se pudo usar el Wi-Fi del reloj: " + (rep.wifiReason ?? "motivo desconocido")
                    if ids == nil { bleAll = true } else { bleIds = rep.fallbackBle }
                } else {
                    // failed over Wi-Fi (cut, radio, list…): those go over Bluetooth now; recording is never retried
                    let retry: [String] = rep.failed.filter { $0.key != "*" && $0.value != "grabando" }.map { $0.key }.sorted()
                    if !retry.isEmpty {
                        bleIds = retry
                        wifiProblem = "el Wi-Fi falló: " + (rep.failed[retry[0]] ?? "motivo desconocido")
                    } else if let g = rep.failed["*"], g != "grabando", ids == nil {
                        bleAll = true
                        wifiProblem = "el Wi-Fi falló: " + g
                    }
                }
            }
            if wifiProblem == nil && failure == nil && report != nil { wifiFailure = nil }
        } else if ids == nil {
            bleAll = true
        } else {
            bleIds = ids ?? []
        }
        // 2. Bluetooth (READ_FILE) for what Wi-Fi could not do
        var usedBle = false
        if (bleAll || !bleIds.isEmpty) && !cancelRequested, let b = ble, conn != nil {
            usedBle = true
            failure = nil
            transport = "Bluetooth"
            phase = WatchWifiModel.bleBusyText
            status = WatchWifiModel.bleBusyText + (wifiProblem.map { " (\($0))" } ?? "")
            if let w = wifiProblem { wifiFailure = w }
            for id in bleIds { setRow(id) { $0.state = "Pendiente (Bluetooth)"; $0.stateOk = true; $0.progress = nil } }
            let knownSha: [String: String] = [:]
            do {
                let r: WifiSyncReport = try await b.sync(ids: bleAll ? nil : bleIds, want: { (e: WatchSessionEntry) -> Bool in
                    !(known.contains(e.id) || loaded.contains(e.id) || sharedRef.downloaded(e.id) != nil)
                }, knownSha: knownSha, listed: { (all: [WatchSessionEntry]) -> Void in
                    for e in all { sharedRef.noteSeen(e.remote) }
                })
                var merged = WifiSyncReport(verified: (report?.verified ?? []) + r.verified, failed: r.failed, fallbackBle: [])
                if let w = report, !bleAll {
                    for (k, v) in w.failed where k != "*" && merged.failed[k] == nil && !merged.verified.contains(k) && !bleIds.contains(k) {
                        merged.failed[k] = v
                    }
                }
                report = merged
            } catch {
                failure = error.localizedDescription
            }
            // the Bluetooth link dropped during the download: wait for the automatic reconnection and continue once
            if lostDuringPass && !cancelRequested {
                let again: [String]? = failure != nil ? (bleAll ? nil : bleIds)
                    : report.map { (r: WifiSyncReport) -> [String] in
                        r.failed.filter { $0.key != "*" && $0.value != "grabando" && $0.value != "Huella SHA-256 distinta" }.map { $0.key }.sorted()
                    }
                if again == nil || !(again ?? []).isEmpty {
                    status = "Se cortó el Bluetooth con el reloj: reconectando para continuar la descarga…"
                    app.log.warn("ble", "enlace perdido durante la descarga; reanudando")
                    var waited: Double = 0
                    while !(connected && ble != nil && conn != nil) && waited < 30 && !cancelRequested {
                        try? await Task.sleep(nanoseconds: 500_000_000)
                        waited += 0.5
                    }
                    if connected, let b2 = ble, !cancelRequested {
                        lostDuringPass = false
                        failure = nil
                        status = WatchWifiModel.bleBusyText + " (reanudando tras el corte)"
                        do {
                            let r2: WifiSyncReport = try await b2.sync(ids: again, want: { (e: WatchSessionEntry) -> Bool in
                                !(known.contains(e.id) || loaded.contains(e.id) || sharedRef.downloaded(e.id) != nil)
                            }, knownSha: knownSha, listed: { (all: [WatchSessionEntry]) -> Void in
                                for e in all { sharedRef.noteSeen(e.remote) }
                            })
                            var m: WifiSyncReport = report ?? WifiSyncReport(verified: [], failed: [:], fallbackBle: [])
                            m.verified += r2.verified
                            for id in again ?? [] { m.failed.removeValue(forKey: id) }
                            for (k, v) in r2.failed { m.failed[k] = v }
                            report = m
                        } catch {
                            failure = error.localizedDescription
                        }
                    }
                }
            }
            if lostDuringPass, var rep = report {
                for (k, v) in rep.failed where v == "pendiente" { rep.failed[k] = "se cortó el Bluetooth con el reloj durante la descarga" }
                report = rep
            }
        }
        // trainings listed during «Descargar todo» (Wi-Fi and/or Bluetooth)
        let seen: [RemoteTraining] = shared.takeSeen()
        if !seen.isEmpty {
            var merged: [RemoteTraining] = []
            var ids2 = Set<String>()
            for t in seen.reversed() where !ids2.contains(t.id) { ids2.insert(t.id); merged.append(t) }
            for r in rows where !ids2.contains(r.id) {
                merged.append(RemoteTraining(id: r.id, ready: r.ready, segments: r.segments, size: r.size,
                                             startRtcMs: r.startRtcMs, activeMs: r.activeMs, etag: r.etag))
            }
            applyList(merged)
        }
        // import what was verified and packed
        let paths: [String] = shared.takeImports()
        if !paths.isEmpty {
            status = "Importando \(paths.count) entrenamiento(s)…"
            await app.importFiles(paths)
        }
        busy = false
        phase = ""
        refreshDownloaded()
        refreshWifiState()
        let via = usedBle ? " por Bluetooth" : ""
        if let f = failure {
            setStatus("Descarga interrumpida\(via): " + f + " Lo ya recibido se conserva y se reanuda la próxima vez.", ok: false)
            return
        }
        guard let rep = report else {
            setStatus(cancelRequested ? "Descarga cancelada." : "Nada que descargar.", ok: !cancelRequested)
            return
        }
        for (id, reason) in rep.failed where id != "*" {
            setRow(id) { (r: inout WatchTrainingRow) in
                r.state = WatchWifiModel.pendingText(reason)
                r.stateOk = false
                r.progress = nil
            }
        }
        if rep.skipped {
            setStatus(manager?.paused == true ? "Descarga por Wi-Fi en pausa." : "Ya hay una descarga en curso.", ok: false)
        } else if !rep.fallbackBle.isEmpty || (rep.wifiUnavailable && !usedBle) {
            setStatus("No se pudo usar el Wi-Fi del reloj y la conexión Bluetooth no está disponible: vuelve a conectar por Bluetooth y pulsa otra vez «Descargar».", ok: false)
        } else if let general = rep.failed["*"] {
            setStatus(general == "grabando" ? WatchWifiModel.refusedText(general)
                      : "No se pudo leer la lista del reloj: " + WatchWifiModel.refusedText(general), ok: false)
        } else if !rep.failed.isEmpty {
            let reasons: [String] = Array(Set(rep.failed.values.map { WatchWifiModel.refusedText($0) })).sorted()
            setStatus("\(rep.verified.count) descargado(s)\(via) y verificado(s) · \(rep.failed.count) pendiente(s): " + reasons.joined(separator: " · "),
                      ok: rep.verified.count > 0)
        } else if rep.verified.isEmpty {
            setStatus(ids == nil ? "No hay entrenamientos nuevos en el reloj." : "Nada que descargar.", ok: true)
        } else {
            setStatus("\(rep.verified.count) entrenamiento(s) descargado(s)\(via), verificado(s) (SHA-256) e importado(s).", ok: true)
            if app.page == .home { app.page = .sessions }
        }
    }
}
