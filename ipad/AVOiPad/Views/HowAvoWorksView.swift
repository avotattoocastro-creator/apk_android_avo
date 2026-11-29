import SwiftUI

/// Versión de la app para mostrar (Info.plist: MARKETING_VERSION y número de build de CI).
enum AvoReleaseInfo {
    static var version: String {
        let v: String = (Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String) ?? "1.0.0"
        let b: String = (Bundle.main.infoDictionary?["CFBundleVersion"] as? String) ?? ""
        return b.isEmpty ? v : "\(v) (\(b))"
    }
}

/// «Cómo funciona AVO» (1.0 oficial, 29/11/2026): el recorrido del dato, de los sensores del caballo a la decisión del
/// entrenador, con el estilo de los diagramas de telemetría IoT que pidió el entrenador (degradado oscuro, tarjetas con
/// halo y flujo animado). Solo explica; no cambia ningún dato.
struct HowAvoWorksView: View {
    let onClose: () -> Void
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    struct Stage: Identifiable {
        let id: Int
        let title: String
        let icon: String
        let color: Color
        let lines: [String]
    }

    static let stages: [Stage] = [
        Stage(id: 0, title: "Sensores", icon: "sensor.tag.radiowaves.forward", color: Color(red: 0.25, green: 0.78, blue: 1.0),
              lines: ["Cincha: IMU 9 ejes y ECG", "Espalda: GNSS RTK centimétrico", "Pecho: pantalla y registro"]),
        Stage(id: 1, title: "Unidad en el caballo", icon: "cpu", color: Color(red: 0.55, green: 0.45, blue: 1.0),
              lines: ["Sincroniza todo al mismo reloj", "Guarda la sesión .avr", "Avisa en directo al jinete"]),
        Stage(id: 2, title: "Red", icon: "antenna.radiowaves.left.and.right", color: Color(red: 0.95, green: 0.35, blue: 0.75),
              lines: ["ESP-NOW entre sensores", "Wi-Fi / USB al iPad", "Correcciones RTK y nube AVO"]),
        Stage(id: 3, title: "Motor AVO", icon: "brain", color: Color(red: 0.93, green: 0.07, blue: 0.16),
              lines: ["Velocidad, zancada y pulso", "Carga, forma y alertas", "Plan de la semana"]),
        Stage(id: 4, title: "Entrenador", icon: "person.crop.circle.badge.checkmark", color: Color(red: 0.32, green: 0.87, blue: 0.25),
              lines: ["Calendario y fichas", "Informes PDF", "Decide con datos"]),
    ]

    var body: some View {
        ZStack {
            LinearGradient(colors: [Color(red: 0.02, green: 0.03, blue: 0.10), Color(red: 0.07, green: 0.04, blue: 0.20),
                                    Color(red: 0.13, green: 0.02, blue: 0.10)],
                           startPoint: .topLeading, endPoint: .bottomTrailing)
                .ignoresSafeArea()
            ScrollView {
                VStack(alignment: .leading, spacing: 22) {
                    HStack {
                        VStack(alignment: .leading, spacing: 4) {
                            Text("Cómo funciona AVO").font(.largeTitle.weight(.bold)).foregroundStyle(.white)
                            Text("Del caballo a la decisión, en cinco pasos").font(.callout).foregroundStyle(.white.opacity(0.7))
                        }
                        Spacer()
                        Button(action: onClose) {
                            Image(systemName: "xmark.circle.fill").font(.title).foregroundStyle(.white.opacity(0.8))
                        }
                        .accessibilityLabel("Cerrar")
                        .accessibilityIdentifier("how.close")
                    }
                    flow
                    Text("Todo se procesa en el iPad. Los datos solo salen si tú los compartes o los subes a tu nube AVO.")
                        .font(.footnote).foregroundStyle(.white.opacity(0.65))
                    Text("AVO Horse \(AvoReleaseInfo.version)").font(.caption2).foregroundStyle(.white.opacity(0.4))
                }
                .padding(28)
            }
        }
        .preferredColorScheme(.dark)
    }

    private var flow: some View {
        ViewThatFits(in: .horizontal) {
            HStack(alignment: .center, spacing: 0) {
                ForEach(Self.stages) { (s: Stage) in
                    card(s).frame(width: 190)
                    if s.id < Self.stages.count - 1 { connector(horizontal: true, color: s.color) }
                }
            }
            VStack(alignment: .leading, spacing: 0) {
                ForEach(Self.stages) { (s: Stage) in
                    card(s).frame(maxWidth: 520)
                    if s.id < Self.stages.count - 1 { connector(horizontal: false, color: s.color).padding(.leading, 40) }
                }
            }
        }
    }

    private func card(_ s: Stage) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            ZStack {
                Circle().fill(s.color.opacity(0.18)).frame(width: 54, height: 54)
                Circle().stroke(s.color.opacity(0.7), lineWidth: 1.5).frame(width: 54, height: 54)
                Image(systemName: s.icon).font(.system(size: 22, weight: .semibold)).foregroundStyle(s.color)
            }
            .shadow(color: s.color.opacity(0.7), radius: 12)
            Text("\(s.id + 1). \(s.title)").font(.headline).foregroundStyle(.white)
            ForEach(s.lines, id: \.self) { (l: String) in
                Text("• \(l)").font(.caption).foregroundStyle(.white.opacity(0.78)).fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(16)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(
            RoundedRectangle(cornerRadius: 18)
                .fill(LinearGradient(colors: [Color.white.opacity(0.09), Color.white.opacity(0.03)],
                                     startPoint: .top, endPoint: .bottom))
        )
        .overlay(RoundedRectangle(cornerRadius: 18).stroke(s.color.opacity(0.55), lineWidth: 1))
        .shadow(color: s.color.opacity(0.35), radius: 18)
        .accessibilityElement(children: .combine)
    }

    /// Línea discontinua con el dato «viajando» (se queda quieta con Reducir movimiento).
    private func connector(horizontal: Bool, color: Color) -> some View {
        let len: CGFloat = horizontal ? 34 : 30
        return TimelineView(.animation(minimumInterval: 1.0 / 30.0, paused: reduceMotion)) { (tl: TimelineViewDefaultContext) in
        let phase: CGFloat = CGFloat(tl.date.timeIntervalSinceReferenceDate.truncatingRemainder(dividingBy: 1.0))
        Canvas { ctx, size in
            var p = Path()
            if horizontal {
                p.move(to: CGPoint(x: 0, y: size.height / 2)); p.addLine(to: CGPoint(x: size.width, y: size.height / 2))
            } else {
                p.move(to: CGPoint(x: size.width / 2, y: 0)); p.addLine(to: CGPoint(x: size.width / 2, y: size.height))
            }
            ctx.stroke(p, with: .color(color.opacity(0.8)),
                       style: StrokeStyle(lineWidth: 2, lineCap: .round, dash: [4, 6], dashPhase: -phase * 20))
        }
        }
        .frame(width: horizontal ? len : 12, height: horizontal ? 12 : len)
        .shadow(color: color, radius: 4)
        .accessibilityHidden(true)
    }
}
