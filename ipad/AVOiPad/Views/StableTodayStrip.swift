import SwiftUI

/// «Cuadra hoy» (1.0 oficial, 29/11/2026): una tarjeta por caballo con semáforo y tres datos (hoy, rápidos de la semana,
/// próximo rápido), al estilo de los paneles de WHOOP y StableForm. Toca una tarjeta para abrir su ficha de hoy.
/// Orientativo: resume el planificador, el entrenador decide.
struct StableTodayStrip: View {
    @Environment(AppModel.self) private var app
    @State private var ficha: PlanFichaRequest? = nil

    var body: some View {
        let wp: WeekPlansModel = app.weekPlans
        let day: String = WeekPlansModel.today
        let rows: [(key: String, name: String, status: StableTodayStatus)] = wp.horses.map { (h: StableIdentityRow) in
            (key: h.code, name: h.name, status: StableTodayStatus.from(wp.plans[h.code], today: day))
        }
        // primero lo que pide atención (Limitar, Vigilar), luego por nombre
        .sorted { (a, b) -> Bool in
            let ra: Int = a.status.level == .unknown ? -1 : a.status.level.rawValue
            let rb: Int = b.status.level == .unknown ? -1 : b.status.level.rawValue
            return ra != rb ? ra > rb : a.name < b.name
        }
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("CUADRA HOY").font(.caption.weight(.semibold)).tracking(0.8).foregroundStyle(Avo.silver)
                if wp.loading {
                    ProgressView().controlSize(.mini)
                    Text(wp.progressText).font(.caption2).foregroundStyle(Avo.textDim).lineLimit(1)
                }
                Spacer()
                Button { app.page = .calendar } label: { Label("Calendario", systemImage: "calendar") }
                    .buttonStyle(.avoSecondary)
            }
            if rows.isEmpty {
                Text("Sin caballos activos con sesiones.").font(.caption).foregroundStyle(Avo.textDim)
            } else {
                ScrollView(.horizontal, showsIndicators: false) {
                    // todas las tarjetas alineadas arriba y con la misma altura (boceto del entrenador 30/11/2026)
                    HStack(alignment: .top, spacing: 10) {
                        ForEach(rows, id: \.key) { (r: (key: String, name: String, status: StableTodayStatus)) in
                            card(r.key, r.name, r.status, day: day)
                        }
                    }
                }
            }
        }
        .task {
            // tras el arranque: el cálculo del motor nunca compite con la primera pantalla
            try? await Task.sleep(nanoseconds: 1_500_000_000)
            app.weekPlans.loadAll()
        }
        .sheet(item: $ficha) { (r: PlanFichaRequest) in
            PlanFichaView(request: r, close: { ficha = nil }, openSession: { (id: String) in
                ficha = nil
                if let s = app.sessions.first(where: { $0.id == id }) { app.select(s); app.page = .keyData }
            })
            .environment(app)
            .avoColorScheme()
        }
        .accessibilityIdentifier("dashboard.stableToday")
    }

    private func card(_ key: String, _ name: String, _ s: StableTodayStatus, day: String) -> some View {
        Button {
            ficha = PlanFichaRequest(horseKey: key, horseName: name, day: day)
        } label: {
            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 8) {
                    Circle().fill(s.level.color).frame(width: 10, height: 10)
                        .shadow(color: s.level.color.opacity(0.8), radius: 5)
                    Text(name).font(.callout.weight(.semibold)).foregroundStyle(Avo.text).lineLimit(1)
                    Spacer(minLength: 0)
                    Text(s.level.title).font(.caption2.weight(.semibold)).foregroundStyle(s.level.color)
                }
                HStack(spacing: 14) {
                    metric("Hoy", s.today)
                    metric("Rápidos", s.fast)
                    metric("Próximo", s.nextFast)
                }
                Text(s.reason).font(.caption2).foregroundStyle(Avo.textDim).lineLimit(1)
            }
            .padding(12)
            .frame(width: 250, height: 118, alignment: .topLeading)
            .background(Avo.cardBrush, in: RoundedRectangle(cornerRadius: 12))
            .overlay(RoundedRectangle(cornerRadius: 12).stroke(s.level.color.opacity(0.45), lineWidth: 1))
        }
        .buttonStyle(.plain)
        .accessibilityElement(children: .combine)
        .accessibilityLabel("\(name): \(s.level.title). Hoy \(s.today). Rápidos \(s.fast). \(s.reason)")
        .accessibilityIdentifier("dashboard.stableToday.\(key)")
    }

    private func metric(_ label: String, _ value: String) -> some View {
        VStack(alignment: .leading, spacing: 1) {
            Text(label).font(.caption2).foregroundStyle(Avo.textDim)
            Text(value).font(.callout.weight(.semibold).monospacedDigit()).foregroundStyle(Avo.text).lineLimit(1)
        }
    }
}
