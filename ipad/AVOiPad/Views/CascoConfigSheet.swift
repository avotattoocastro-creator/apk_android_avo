import SwiftUI

/// «Configuración del casco» (casco V5, firmware 5.1.0+): brillo con barra, 11 colores, animación, acciones de 1/2/3
/// toques, tiempos de encendido/apagado y apagado automático. Mismo contrato que Android (CASCO_CFG 0x65).
@MainActor @Observable
final class CascoConfigModel {
    var cfg: CascoConfig? = nil
    var status = ""
    var busy = false
    var dirty = false
    private var conn: IosWatchConnection? = nil

    func connectAndRead() async {
        if busy { return }
        busy = true
        defer { busy = false }
        do {
            if conn == nil {
                status = "Buscando el casco por Bluetooth…"
                let report: (String) -> Void = { [weak self] m in Task { @MainActor in self?.status = m } }
                conn = try await IosWatchConnection.open(clientName: WatchPicker.clientName, progress: report)
            }
            try await send(CascoConfig.readRequest(), ok: "Leído del casco")
        } catch {
            status = error.localizedDescription
            conn?.close(); conn = nil
        }
    }

    func save(_ c: CascoConfig, ok: String = "Guardado en el casco") async {
        await run(CascoConfig.writeRequest(c), ok: ok)
    }

    func factory() async { await run(CascoConfig.defaultsRequest(), ok: "Valores de fábrica restablecidos") }

    private func run(_ req: [UInt8], ok: String) async {
        if busy { return }
        busy = true
        defer { busy = false }
        do { try await send(req, ok: ok) } catch { status = error.localizedDescription }
    }

    private func send(_ req: [UInt8], ok: String) async throws {
        guard let c = conn else { status = "Sin conexión con el casco"; return }
        let m = try await c.client.cascoConfig(req)
        switch m.statusEnum {
        case .ok:
            if let k = CascoConfig.decode(m.payload) { cfg = k; dirty = false; status = ok } else { status = "Respuesta del casco ilegible" }
        case .unknownType:
            status = "El equipo conectado (\(c.info.firmware)) no es un casco con firmware 5.1.0 o posterior"
        default:
            status = "El casco respondió: " + BleStatusText.es(m.statusEnum)
        }
    }

    func edit(_ f: (inout CascoConfig) -> Void) {
        guard var k = cfg else { return }
        f(&k)
        cfg = k.sanitized()
        dirty = true
    }

    func close() { conn?.close(); conn = nil }
}

private func rgbColor(_ v: Int) -> Color { Color(hex: UInt32(v & 0xFFFFFF)) }

private let paleta: [Int] = [0xFF0000, 0xFF4600, 0xFFA000, 0xFFFF00, 0x80FF00, 0x00FF00, 0x00FFA0, 0x00FFFF,
                             0x003CFF, 0x0000FF, 0x8000FF, 0xFF00FF, 0xFF0060, 0xFFFFFF]

struct CascoConfigSheet: View {
    @Environment(\.dismiss) private var dismiss
    @State private var model = CascoConfigModel()
    @State private var brightness: Double = 100
    @State private var editing: Int? = nil
    @State private var askFactory = false

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 14) {
                    if !model.status.isEmpty {
                        HStack(spacing: 6) {
                            if model.busy { ProgressView().controlSize(.mini) }
                            Text(model.status).font(.caption).foregroundStyle(Avo.cyan)
                        }
                    }
                    if let k = model.cfg { content(k) } else {
                        AvoCard(title: "Casco", subtitle: "Enciende el casco y acércalo al iPad (cierra la app del móvil: admite una sola conexión)") {
                            Button("Conectar y leer") { Task { await model.connectAndRead() } }
                                .buttonStyle(.borderedProminent).tint(Avo.red).disabled(model.busy)
                        }
                    }
                }
                .padding(20)
            }
            .background(Avo.bg)
            .navigationTitle("Configuración del casco")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cerrar") { model.close(); dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Guardar") { if let k = model.cfg { Task { await model.save(k) } } }
                        .disabled(!model.dirty || model.busy)
                }
            }
            .task { await model.connectAndRead(); brightness = Double(model.cfg?.brightness ?? 100) }
            .onDisappear { model.close() }
            .confirmationDialog("¿Volver a los valores de fábrica del casco?", isPresented: $askFactory, titleVisibility: .visible) {
                Button("Restablecer", role: .destructive) {
                    Task { await model.factory(); brightness = Double(model.cfg?.brightness ?? 100) }
                }
            }
        }
    }

    @ViewBuilder private func content(_ k: CascoConfig) -> some View {
        AvoCard(title: "Vista previa", subtitle: "Así se ve con RTK fix") {
            HStack(spacing: 8) {
                ForEach(0..<8, id: \.self) { i in
                    let v = k.pattern == .alterno && i % 2 == 1 ? k.colors[CascoConfig.LedColor.acompanante.rawValue] : k.colors[CascoConfig.LedColor.gpsFix.rawValue]
                    Circle().fill(k.ring == .apagado ? Color.gray.opacity(0.4) : rgbColor(v).opacity(0.35 + 0.65 * Double(k.brightness) / 100))
                        .frame(width: 26, height: 26)
                }
            }
        }
        AvoCard(title: "Brillo de los LED", subtitle: "100 % es el máximo seguro del casco (consumo y calor). Se aplica al soltar la barra") {
            HStack {
                Image(systemName: "sun.min")
                Slider(value: $brightness, in: 5...100, step: 1, onEditingChanged: { editingNow in
                    if !editingNow { var n = k; n.brightness = Int(brightness); Task { await model.save(n, ok: "Brillo \(Int(brightness)) % guardado") } }
                })
                Image(systemName: "sun.max.fill")
                Text("\(Int(brightness)) %").monospacedDigit().frame(width: 52, alignment: .trailing)
            }
        }
        AvoCard(title: "Colores", subtitle: "Toca un color para cambiarlo") {
            VStack(alignment: .leading, spacing: 4) {
                ForEach(CascoConfig.LedColor.allCases) { lc in
                    Button { editing = editing == lc.rawValue ? nil : lc.rawValue } label: {
                        HStack {
                            Circle().fill(rgbColor(k.colors[lc.rawValue])).frame(width: 24, height: 24).overlay(Circle().stroke(Avo.line))
                            Text(lc.texto).foregroundStyle(Avo.text)
                            Spacer()
                            Text(String(format: "#%06X", k.colors[lc.rawValue])).font(.caption.monospaced()).foregroundStyle(Avo.textDim)
                        }
                    }
                    if editing == lc.rawValue { colorEditor(lc.rawValue, k.colors[lc.rawValue]) }
                }
            }
        }
        AvoCard(title: "Animación del estado") {
            VStack(alignment: .leading, spacing: 10) {
                Picker("Patrón", selection: Binding(get: { k.pattern }, set: { v in model.edit { $0.pattern = v } })) {
                    ForEach(CascoConfig.Pattern.allCases) { Text($0.texto).tag($0) }
                }.pickerStyle(.segmented)
                HStack {
                    Text("Velocidad")
                    Slider(value: Binding(get: { Double(k.speedDs) }, set: { v in model.edit { $0.speedDs = Int(v) } }), in: 2...50, step: 1)
                    Text(String(format: "%.1f s", Double(k.speedDs) / 10)).monospacedDigit().frame(width: 52)
                }
                Picker("Anillo", selection: Binding(get: { k.ring }, set: { v in model.edit { $0.ring = v } })) {
                    ForEach(CascoConfig.RingMode.allCases) { Text($0.texto).tag($0) }
                }.pickerStyle(.segmented)
            }
        }
        AvoCard(title: "Toques en el táctil", subtitle: "Siempre queda «Conectar móvil» en algún toque; con un móvil esperando, 1 toque lo confirma") {
            VStack(alignment: .leading, spacing: 6) {
                tapPicker("1 toque", k.tap1) { v in model.edit { $0.tap1 = v } }
                tapPicker("2 toques", k.tap2) { v in model.edit { $0.tap2 = v } }
                tapPicker("3 toques", k.tap3) { v in model.edit { $0.tap3 = v } }
            }
        }
        AvoCard(title: "Encendido y apagado", subtitle: "El apagado automático no actúa mientras graba, carga o hay sesión") {
            VStack(alignment: .leading, spacing: 8) {
                row("Mantener para encender", String(format: "%.1f s", Double(k.onHoldMs) / 1000),
                    Binding(get: { Double(k.onHoldMs) }, set: { v in model.edit { $0.onHoldMs = Int(v) } }), 500...5000, 100)
                row("Mantener para apagar", String(format: "%.1f s", Double(k.offHoldMs) / 1000),
                    Binding(get: { Double(k.offHoldMs) }, set: { v in model.edit { $0.offHoldMs = Int(v) } }), 1000...8000, 100)
                row("Apagado automático", k.autoOffMin == 0 ? "Nunca" : "\(k.autoOffMin) min",
                    Binding(get: { Double(k.autoOffMin) }, set: { v in model.edit { $0.autoOffMin = Int(v) } }), 0...240, 5)
            }
        }
        HStack {
            Button("Guardar en el casco") { Task { await model.save(k) } }
                .buttonStyle(.borderedProminent).tint(Avo.red).disabled(!model.dirty || model.busy)
            Button("Descartar cambios") { Task { await model.connectAndRead(); brightness = Double(model.cfg?.brightness ?? 100) } }
                .disabled(model.busy)
            Spacer()
            Button("Valores de fábrica", role: .destructive) { askFactory = true }.disabled(model.busy)
        }
    }

    private func colorEditor(_ idx: Int, _ value: Int) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            LazyVGrid(columns: Array(repeating: GridItem(.fixed(34)), count: 7), spacing: 6) {
                ForEach(paleta, id: \.self) { c in
                    RoundedRectangle(cornerRadius: 7).fill(rgbColor(c)).frame(width: 32, height: 32)
                        .overlay(RoundedRectangle(cornerRadius: 7).stroke(c == value ? Avo.red : Avo.line, lineWidth: c == value ? 3 : 1))
                        .onTapGesture { model.edit { $0.colors[idx] = c } }
                }
            }
            ForEach([16, 8, 0], id: \.self) { (sh: Int) in
                let n: String = sh == 16 ? "R" : (sh == 8 ? "G" : "B")
                HStack {
                    Text("\(n) \((value >> sh) & 0xFF)").font(.caption.monospaced()).frame(width: 52, alignment: .leading)
                    Slider(value: Binding(get: { Double((value >> sh) & 0xFF) }, set: { v in
                        model.edit { $0.colors[idx] = ($0.colors[idx] & ~(0xFF << sh)) | (Int(v) << sh) }
                    }), in: 0...255, step: 1)
                }
            }
        }
        .padding(.leading, 8).padding(.bottom, 6)
    }

    private func tapPicker(_ label: String, _ v: CascoConfig.TapAction, _ set: @escaping (CascoConfig.TapAction) -> Void) -> some View {
        HStack {
            Text(label).foregroundStyle(Avo.textDim).frame(width: 80, alignment: .leading)
            Picker(label, selection: Binding(get: { v }, set: set)) {
                ForEach(CascoConfig.TapAction.allCases) { Text($0.texto).tag($0) }
            }
            Spacer()
        }
    }

    private func row(_ label: String, _ value: String, _ b: Binding<Double>, _ r: ClosedRange<Double>, _ step: Double) -> some View {
        HStack {
            Text(label).frame(width: 190, alignment: .leading)
            Slider(value: b, in: r, step: step)
            Text(value).monospacedDigit().frame(width: 64, alignment: .trailing)
        }
    }
}
