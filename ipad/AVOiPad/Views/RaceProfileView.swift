import SwiftUI
import Charts

/// «Análisis de carreras» of a horse (trainer's sketch 28/11/2026: button next to «Añadir carrera» in the Cuadra).
/// Full screen: grade 1–10 of every race, in which conditions the horse runs better (state of the track, pace of the race,
/// position in the first half, distance, draw, field size, rest and preparation), the trajectory (position in each
/// 200 m sector) and the table of races. The engine computes everything (AVO Race Profile 1.0.0); this view only draws it.
struct RaceProfileView: View {
    @Environment(AppModel.self) private var app
    @Environment(\.dismiss) private var dismiss
    let horseCode: String
    let horseName: String

    @State private var showMethod: Bool = false
    @State private var pdfFile: ExportedFile? = nil
    @State private var pdfError: String = ""

    var body: some View {
        let p = app.races.profile(horse: horseCode)
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 14) {
                    if let r = p.result {
                        headline(r)
                        conclusions(r)
                        HStack(alignment: .top, spacing: 14) {
                            gradeChart(r).frame(maxWidth: .infinity)
                            trajectoryChart(r).frame(maxWidth: .infinity)
                        }
                        factorsGrid(r)
                        racesTable(r)
                        methodCard(r)
                    } else if !p.error.isEmpty {
                        AvoCard { AvoNoData(text: "El motor no pudo analizar las carreras: " + p.error) }
                    } else {
                        AvoCard { AvoNoData(text: "Sin carreras de \(horseName). Añádelas con «Añadir carrera».") }
                    }
                }
                .padding(18)
            }
            .background(Avo.bg)
            .navigationTitle("Análisis de carreras · \(horseName)")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarLeading) {
                    Button("Cerrar") { dismiss() }.accessibilityIdentifier("raceProfile.close")
                }
                // boceto del entrenador 28/11/2026: «Botón informe PDF» arriba a la derecha
                ToolbarItem(placement: .topBarTrailing) {
                    Button {
                        do { pdfFile = try app.races.exportProfilePdf(horse: horseCode, name: horseName) }
                        catch { pdfError = error.localizedDescription }
                    } label: {
                        Label("Informe PDF", systemImage: "doc.richtext")
                    }
                    .buttonStyle(.avoPrimary)
                    .disabled(p.result == nil)
                    .accessibilityIdentifier("raceProfile.pdf")
                }
            }
        }
        .fullScreenCover(item: $pdfFile) { (f: ExportedFile) in
            PdfViewerSheet(file: f)
                .avoColorScheme()
        }
        .alert("Informe PDF", isPresented: Binding(get: { !pdfError.isEmpty }, set: { if !$0 { pdfError = "" } })) {
            Button("Aceptar", role: .cancel) {}
        } message: {
            Text(pdfError)
        }
    }

    // ------------------------------------------------------------------ headline
    private func headline(_ r: RaceProfileResult) -> some View {
        AvoCard {
            HStack(alignment: .center, spacing: 18) {
                RaceGradeBadge(grade: r.meanGrade, size: 74)
                VStack(alignment: .leading, spacing: 4) {
                    Text("NOTA MEDIA EN CARRERA").font(.caption.weight(.semibold)).tracking(0.8).foregroundStyle(Avo.silver)
                    Text("\(r.graded) de \(r.races) carreras con nota · \(RaceProfileText.trend(r.trend))")
                        .font(.headline).foregroundStyle(Avo.text)
                    if let l = r.last3 {
                        Text("Últimas 3: \(RaceProfileText.grade(l))" + (r.before.map { " · anteriores: \(RaceProfileText.grade($0))" } ?? ""))
                            .font(.callout).foregroundStyle(Avo.textDim)
                    }
                }
                Spacer()
                VStack(alignment: .trailing, spacing: 6) {
                    AvoPill(text: "NO VERIFICADO", color: Avo.warn)
                    Text("Motor \(r.engine) · Race Profile \(r.version)").font(.caption2).foregroundStyle(Avo.textDim)
                }
            }
        }
    }

    private func conclusions(_ r: RaceProfileResult) -> some View {
        AvoCard(title: "Qué dicen sus carreras") {
            VStack(alignment: .leading, spacing: 8) {
                ForEach(Array(r.conclusions.enumerated()), id: \.offset) { (x: (offset: Int, element: String)) in
                    HStack(alignment: .top, spacing: 8) {
                        Circle().fill(x.offset == 0 ? Avo.red : Avo.blue).frame(width: 7, height: 7).padding(.top, 7)
                        Text(x.element).font(.callout).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
                    }
                }
                ForEach(r.warnings, id: \.self) { (w: String) in
                    Label(w, systemImage: "exclamationmark.triangle").font(.caption).foregroundStyle(Avo.warn)
                }
            }
        }
    }

    // ------------------------------------------------------------------ charts
    private func gradeChart(_ r: RaceProfileResult) -> some View {
        AvoCard(title: "Nota por carrera", subtitle: "De la más antigua a la última") {
            let rows: [RaceProfileRace] = r.perRace.filter { $0.grade != nil }
            if rows.isEmpty {
                AvoNoData()
            } else {
                Chart(rows) { (x: RaceProfileRace) in
                    BarMark(x: .value("Carrera", shortLabel(x)), y: .value("Nota", x.grade ?? 0))
                        .foregroundStyle(RaceGradeBadge.color(x.grade))
                        .annotation(position: .top) {
                            Text(RaceProfileText.grade(x.grade)).font(.caption2.weight(.bold)).foregroundStyle(Avo.text)
                        }
                }
                .chartYScale(domain: 0...10)
                .frame(height: 230)
            }
        }
    }

    private func trajectoryChart(_ r: RaceProfileResult) -> some View {
        AvoCard(title: "Trayectoria en carrera", subtitle: "Posición en cada parcial hasta la meta (arriba = delante)") {
            let rows: [RaceProfileRace] = r.perRace.filter { !$0.path.isEmpty }
            if rows.isEmpty {
                AvoNoData(text: "Los PDF de estas carreras no traen la posición por parcial.")
            } else {
                Chart {
                    ForEach(rows) { (x: RaceProfileRace) in
                        ForEach(x.path, id: \.toFinishM) { (pt: RaceProfilePathPoint) in
                            LineMark(x: .value("Metros a meta", pt.toFinishM), y: .value("Posición", pt.position))
                                .foregroundStyle(by: .value("Carrera", shortLabel(x)))
                                .interpolationMethod(.monotone)
                            PointMark(x: .value("Metros a meta", pt.toFinishM), y: .value("Posición", pt.position))
                                .foregroundStyle(by: .value("Carrera", shortLabel(x)))
                                .symbolSize(18)
                        }
                    }
                }
                .chartXScale(domain: .automatic(includesZero: true, reversed: true))
                .chartYScale(domain: .automatic(includesZero: false, reversed: true))
                .chartXAxisLabel("metros a meta")
                .chartYAxisLabel("posición")
                .frame(height: 230)
            }
        }
    }

    private func shortLabel(_ x: RaceProfileRace) -> String {
        let d: String = x.date.count >= 10 ? String(x.date.dropFirst(8).prefix(2)) + "/" + String(x.date.dropFirst(5).prefix(2)) : "—"
        return d + " " + x.hippodrome
    }

    // ------------------------------------------------------------------ factors
    private func factorsGrid(_ r: RaceProfileResult) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("EN QUÉ CONDICIONES CORRE MEJOR").font(.caption.weight(.semibold)).tracking(0.8).foregroundStyle(Avo.silver)
            LazyVGrid(columns: [GridItem(.flexible(), spacing: 14), GridItem(.flexible(), spacing: 14)], spacing: 14) {
                ForEach(r.factors) { (f: RaceProfileFactor) in factorCard(f) }
            }
        }
    }

    private func factorCard(_ f: RaceProfileFactor) -> some View {
        AvoCard(fill: true) {
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text(f.title).font(.headline).foregroundStyle(Avo.text)
                    Spacer()
                    AvoPill(text: confidenceText(f.confidence), color: confidenceColor(f.confidence))
                }
                if let p = f.preferenceText {
                    Label("Mejor: \(p)", systemImage: "star.fill").font(.callout.weight(.semibold)).foregroundStyle(Avo.ok)
                }
                ForEach(f.groups) { (g: RaceProfileGroup) in
                    HStack(spacing: 8) {
                        Text(g.label).font(.caption).foregroundStyle(Avo.text).frame(width: 190, alignment: .leading).lineLimit(1)
                        GeometryReader { geo in
                            ZStack(alignment: .leading) {
                                RoundedRectangle(cornerRadius: 3).fill(Avo.surface2)
                                RoundedRectangle(cornerRadius: 3).fill(RaceGradeBadge.color(g.mean))
                                    .frame(width: geo.size.width * CGFloat(max(0, min(10, g.mean ?? 0)) / 10))
                            }
                        }
                        .frame(height: 12)
                        Text(RaceProfileText.grade(g.mean)).font(.caption.monospacedDigit().weight(.semibold))
                            .foregroundStyle(Avo.text).frame(width: 34, alignment: .trailing)
                        Text("(\(g.races))").font(.caption2.monospacedDigit()).foregroundStyle(Avo.textDim).frame(width: 30, alignment: .leading)
                    }
                }
                Text(f.reading).font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
        }
    }

    private func confidenceText(_ c: String) -> String {
        switch c {
        case "ALTA": return "CONFIANZA ALTA"
        case "MEDIA": return "CONFIANZA MEDIA"
        case "BAJA": return "POCAS CARRERAS"
        default: return "SIN DATOS"
        }
    }
    private func confidenceColor(_ c: String) -> Color {
        switch c {
        case "ALTA": return Avo.ok
        case "MEDIA": return Avo.blue
        case "BAJA": return Avo.warn
        default: return Avo.textDim
        }
    }

    // ------------------------------------------------------------------ table of races
    private func racesTable(_ r: RaceProfileResult) -> some View {
        AvoCard(title: "Carreras", subtitle: "Ritmo y colocación salen de los parciales del PDF; preparación, de sus entrenamientos en este iPad") {
            ScrollView(.horizontal) {
                VStack(alignment: .leading, spacing: 0) {
                    HStack(spacing: 10) {
                        head("Nota", 60); head("Fecha", 86); head("Carrera", 220); head("Dist.", 64); head("Terreno", 110)
                        head("Ritmo", 120); head("Colocación", 120); head("Últ. 600", 120); head("Preparación", 130)
                        head("Descanso", 80); head("Puesto", 60)
                    }
                    .padding(.vertical, 6)
                    ForEach(Array(r.perRace.reversed())) { (x: RaceProfileRace) in
                        Divider().background(Avo.line)
                        HStack(spacing: 10) {
                            RaceGradeBadge(grade: x.grade, size: 40).frame(width: 60, alignment: .leading)
                            cell(x.date, 86)
                            VStack(alignment: .leading, spacing: 1) {
                                Text(x.name).font(.footnote.weight(.semibold)).foregroundStyle(Avo.text).lineLimit(1)
                                Text(x.hippodrome).font(.caption2).foregroundStyle(Avo.textDim).lineLimit(1)
                            }
                            .frame(width: 220, alignment: .leading)
                            cell(x.distanceM.map { AvoFormat.n0($0) + " m" } ?? "—", 64)
                            cell(goingText(x.going), 110)
                            cell(RaceProfileText.pace(x.pace), 120)
                            cell(RaceProfileText.style(x.style) + (x.gained600.map { $0 > 0 ? " · +\($0)" : ($0 < 0 ? " · \($0)" : "") } ?? ""), 120)
                            cell(finishText(x), 120)
                            cell(RaceProfileText.prep(x.prepGroup), 130)
                            cell(x.restDays.map { "\(Int($0)) d" } ?? "—", 80)
                            cell(x.place.map { "\($0).º/\(x.field)" } ?? "—", 60)
                        }
                        .padding(.vertical, 6)
                        .accessibilityIdentifier("raceProfile.row.\(x.id)")
                    }
                }
            }
        }
    }

    private func head(_ t: String, _ w: CGFloat) -> some View {
        Text(t.uppercased()).font(.caption2.weight(.semibold)).foregroundStyle(Avo.textDim).frame(width: w, alignment: .leading)
    }
    private func cell(_ t: String, _ w: CGFloat) -> some View {
        Text(t).font(.footnote).foregroundStyle(Avo.text).lineLimit(1).frame(width: w, alignment: .leading)
    }
    private func goingText(_ raw: String) -> String { RaceGoing(rawValue: raw)?.spanish ?? "Sin dato" }
    private func finishText(_ x: RaceProfileRace) -> String {
        guard let s = x.last600S else { return "—" }
        var t: String = RaceFormat.seconds(s)
        if let f = x.finishVsField { t += " (" + (f >= 0 ? "+" : "−") + AvoFormat.f(abs(f) * 100, 1) + " %)" }
        return t
    }

    // ------------------------------------------------------------------ method
    private func methodCard(_ r: RaceProfileResult) -> some View {
        AvoCard(title: "Cómo se calcula") {
            DisclosureGroup(isExpanded: $showMethod) {
                VStack(alignment: .leading, spacing: 6) {
                    Text("Nota 1–10 = 1 + 9 × (40 % puesto + 35 % margen + 25 % final). Puesto: 1 al ganar y 0 al ser último. Margen: baja con los segundos al ganador (2 s ≈ 10 cuerpos la dejan en 0,37). Final: sus últimos 600 m frente a la mediana de todos los participantes (±3 % = de 0 a 1). Si falta una parte, las otras se reparten su peso.")
                    Text("Ritmo: velocidad de la cabeza en los 600 m finales frente a la de antes. Lenta si el final es un 4 % más rápido o más; rápida si es un 2 % más lento o más. Colocación: su posición media en la primera mitad.")
                    Text("Preferencias: nota media de cada grupo frente al resto, con al menos 1 punto de diferencia. Confianza alta con 4 o más carreras a cada lado; media con 2–3; con 1 carrera, «pocas carreras».")
                    Text("Preparación: entrenamientos de este caballo en el iPad antes del día de la carrera; trabajo rápido = velocidad máxima ≥ 43,2 km/h.")
                    Text(r.validation).foregroundStyle(Avo.warn)
                }
                .font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                .padding(.top, 6)
            } label: {
                Text("Fórmulas y umbrales").font(.callout.weight(.semibold)).foregroundStyle(Avo.text)
            }
        }
    }
}

/// Grade 1–10 of a race, round badge with its colour (also in each row of «Carreras de …»).
struct RaceGradeBadge: View {
    let grade: Double?
    var size: CGFloat = 44

    static func color(_ g: Double?) -> Color {
        guard let v = g, v.isFinite else { return Avo.textDim }
        if v >= 8.5 { return Avo.ok }
        if v >= 7.0 { return Avo.blue }
        if v >= 5.0 { return Avo.cyan }
        if v >= 3.0 { return Avo.warn }
        return Avo.bad
    }

    var body: some View {
        let c: Color = RaceGradeBadge.color(grade)
        ZStack {
            Circle().fill(c.opacity(0.16))
            Circle().stroke(c, lineWidth: max(2, size / 18))
            Text(RaceProfileText.grade(grade))
                .font(.system(size: size * 0.38, weight: .bold, design: .rounded)).monospacedDigit()
                .foregroundStyle(c)
                .minimumScaleFactor(0.6)
        }
        .frame(width: size, height: size)
        .accessibilityLabel(grade.map { "Nota \(AvoFormat.f($0, 1)) de 10" } ?? "Sin nota")
    }
}
