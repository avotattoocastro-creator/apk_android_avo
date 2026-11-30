import Foundation

/// «Informe PDF» of the «Análisis de carreras» of a horse (trainer's sketch 28/11/2026: button at the top right of that
/// screen). Same look as the other AVO reports (dark band with the logo, red titles, tiles, dark-header tables) and the
/// same content as the screen (engine result, Core/RaceProfile.swift): average grade, conclusions, grade of each race,
/// trajectory, conditions and the table of races. As in the race PDF, the «cómo se calcula» stays only on the screen.
struct RaceProfilePdfData {
    var horseName: String
    var result: RaceProfileResult
    var createdAt: Date = Date()
}

extension ReportBuilder {
    static func raceProfilePdf(_ d: RaceProfilePdfData) -> Data {
        RaceProfilePdfWriter(d).build()
    }
}

private final class RaceProfilePdfWriter {
    let d: RaceProfilePdfData
    let pdf: PdfDocument = PdfDocument()
    var y: Double = 0
    let m: Double = 40
    let w: Double = PdfDocument.a4Width - 80
    var page: Int = 0
    static let green: AvoRGB = (r: 0x1F, g: 0x9D, b: 0x45)
    static let blue: AvoRGB = (r: 0x1F, g: 0x6F, b: 0xD1)
    static let cyan: AvoRGB = (r: 0x2B, g: 0x86, b: 0x9B)
    static let amber: AvoRGB = (r: 0xA8, g: 0x6F, b: 0x00)
    static let grey: AvoRGB = (r: 0x8A, g: 0x8C, b: 0x93)
    static let series: [AvoRGB] = [(r: 0x1F, g: 0x6F, b: 0xD1), (r: 0x1F, g: 0x9D, b: 0x45), (r: 0xE0, g: 0x7B, b: 0x00),
                                   (r: 0x9B, g: 0x3F, b: 0xC9), (r: 0xD5, g: 0x0F, b: 0x27), (r: 0x2B, g: 0x86, b: 0x9B),
                                   (r: 0x6B, g: 0x4E, b: 0x16), (r: 0x55, g: 0x57, b: 0x5E)]

    init(_ d: RaceProfilePdfData) {
        self.d = d
        pdf.title = "Análisis de carreras · " + d.horseName
    }

    static func gradeColor(_ g: Double?) -> AvoRGB {
        guard let v = g, v.isFinite else { return grey }
        if v >= 8.5 { return green }
        if v >= 7.0 { return blue }
        if v >= 5.0 { return cyan }
        if v >= 3.0 { return amber }
        return ReportBuilder.red
    }

    // ------------------------------------------------------------------ page furniture
    func header() {
        pdf.newPage()
        page += 1
        let band: Double = ReportBuilder.headerBand
        pdf.fillRect(0, 0, pdf.width, band, ReportBuilder.dark)
        pdf.fillRect(0, band, pdf.width, 3, ReportBuilder.red)
        var lx: Double = m
        if let h = ReportLogo.head {
            let hh: Double = band - 14
            let hw: Double = hh * Double(h.width) / Double(h.height)
            pdf.image(h.jpeg, pixelWidth: h.width, pixelHeight: h.height, lx, 7, hw, hh)
            lx += hw + 8
        }
        if let t = ReportLogo.text {
            let th: Double = band - 26
            let tw: Double = th * Double(t.width) / Double(t.height)
            pdf.image(t.jpeg, pixelWidth: t.width, pixelHeight: t.height, lx, 13, tw, th)
        } else {
            pdf.text(lx, 26, "AVO PERFORMANCE HORSE", size: 16, bold: true, color: ReportBuilder.white)
        }
        pdf.text(pdf.width - m, 20, "Análisis de carreras", size: 11, bold: true, color: ReportBuilder.white, align: .right)
        pdf.text(pdf.width - m, 40, d.horseName, size: 9, bold: false, color: (r: 0xC9, g: 0xCB, b: 0xD1), align: .right)
        pdf.text(pdf.width - m, 56, "\(d.result.races) carreras · " + MadridTime.format(d.createdAt, "dd/MM/yyyy HH:mm"), size: 8,
                 bold: false, color: (r: 0x9C, g: 0x9D, b: 0xA4), align: .right)
        y = band + 20
        pdf.line(m, pdf.height - 34, pdf.width - m, pdf.height - 34, ReportBuilder.lineColor)
        pdf.text(m, pdf.height - 28, "Motor \(d.result.engine) · Race Profile \(d.result.version) · Orientativo, NO VERIFICADO con caballos reales: no sustituye al criterio del entrenador.",
                 size: 6.8, bold: false, color: ReportBuilder.dim)
        pdf.text(pdf.width - m, pdf.height - 28, "Página \(page)", size: 7, bold: false, color: ReportBuilder.dim, align: .right)
    }

    func ensure(_ h: Double) { if y + h > pdf.height - 50 { header() } }

    func title(_ t: String, keep: Double = 90) {
        ensure(44 + keep)
        y += 8
        pdf.text(m, y, t.uppercased(), size: 11, bold: true, color: ReportBuilder.red)
        y += 16
        pdf.line(m, y, m + w, y, ReportBuilder.lineColor)
        y += 8
    }

    func paragraph(_ text: String, x: Double? = nil, width: Double? = nil, size: Double = 9, bold: Bool = false,
                   color: AvoRGB = ReportBuilder.ink) {
        if text.isEmpty { return }
        let px: Double = x ?? m
        let pw: Double = width ?? w
        let est: Double = Double(PdfDocument.lineCount(text, pw, size: size, bold: bold)) * size * 1.3 + 4
        ensure(est)
        let used: Double = pdf.paragraph(px, y, pw, text, size: size, bold: bold, color: color, leading: 1.3)
        y += used + 4
    }

    func bullets(_ items: [String], size: Double = 8.8, dot: AvoRGB = ReportBuilder.red) {
        for t in items where !t.isEmpty {
            let est: Double = Double(PdfDocument.lineCount(t, w - 12, size: size, bold: false)) * size * 1.3 + 3
            ensure(est)
            pdf.circle(m + 3, y + 4, 1.6, dot)
            let used: Double = pdf.paragraph(m + 12, y, w - 12, t, size: size, bold: false, color: ReportBuilder.ink, leading: 1.3)
            y += used + 3
        }
        y += 3
    }

    func tiles(_ tiles: [(label: String, value: String, caption: String?)]) {
        ensure(66)
        let tw: Double = w / Double(max(1, tiles.count))
        var size: Double = 15
        while size > 8 && tiles.contains(where: { PdfDocument.measureText($0.value, size, false) > tw - 6 }) { size -= 0.5 }
        for (k, t) in tiles.enumerated() {
            let x: Double = m + Double(k) * tw
            pdf.text(x + tw / 2, y + 6 + (15 - size) * 0.5, t.value, size: size, bold: false, color: ReportBuilder.ink, align: .center)
            pdf.text(x + tw / 2, y + 27, t.label.uppercased(), size: 6.5, bold: true, color: ReportBuilder.dim, align: .center)
            if let c = t.caption, !c.isEmpty {
                pdf.text(x + tw / 2, y + 38, c, size: 6.5, bold: false, color: ReportBuilder.dim, align: .center)
            }
            pdf.line(x + 6, y + 54, x + tw - 6, y + 54, ReportBuilder.lineColor, width: 0.5)
            if k < tiles.count - 1 { pdf.line(x + tw, y + 4, x + tw, y + 48, ReportBuilder.lineColor, width: 0.5) }
        }
        y += 62
    }

    func table(_ head: [String], _ cols: [Double], _ rows: [[String]], colors: [AvoRGB?] = [], size: Double = 7.3) {
        let total: Double = cols.reduce(0, +)
        let cw: [Double] = cols.map { $0 * w / total }
        func headRow() {
            ensure(34)
            pdf.fillRect(m, y, w, 16, ReportBuilder.dark)
            var x: Double = m + 4
            for i in 0..<head.count {
                pdf.text(x, y + 4, head[i], size: size, bold: true, color: ReportBuilder.white)
                x += cw[i]
            }
            y += 18
        }
        headRow()
        for (r, row) in rows.enumerated() {
            if y + 15 > pdf.height - 50 { header(); headRow() }
            if r % 2 == 1 { pdf.fillRect(m, y - 1, w, 14, ReportBuilder.panel) }
            var x: Double = m + 4
            for i in 0..<min(head.count, row.count) {
                var cell: [UInt16] = Array(row[i].utf16)
                while cell.count > 3 && PdfDocument.measureText(String(decoding: cell, as: UTF16.self), size, false) > cw[i] - 6 {
                    cell.removeLast(2)
                }
                // first column: the grade, in its colour
                let c: AvoRGB = (i == 0 ? (colors[safe: r] ?? nil) : nil) ?? ReportBuilder.ink
                pdf.text(x, y + 2, String(decoding: cell, as: UTF16.self), size: size, bold: i == 0, color: c)
                x += cw[i]
            }
            y += 14
        }
        y += 6
    }

    // ------------------------------------------------------------------ charts
    /// Grade of each race (oldest to newest), 0–10, bar coloured by the grade.
    func gradeChart(_ races: [RaceProfileRace]) {
        let rows: [RaceProfileRace] = races.filter { $0.grade != nil }
        guard !rows.isEmpty else { return }
        let h: Double = 150
        ensure(h + 30)
        pdf.text(m, y, "NOTA POR CARRERA (DE LA MÁS ANTIGUA A LA ÚLTIMA)", size: 8, bold: true, color: ReportBuilder.dim)
        y += 13
        pdf.fillRect(m, y, w, h, ReportBuilder.panel)
        let x0: Double = m + 24
        let cw: Double = w - 32
        let top: Double = y + 16
        let bottom: Double = y + h - 22
        for k in 0...2 {
            let v: Double = Double(k) * 5
            let yy: Double = bottom - (bottom - top) * v / 10
            pdf.line(x0, yy, m + w - 8, yy, ReportBuilder.lineColor, width: 0.3)
            pdf.text(x0 - 4, yy - 3, AvoFormat.n0(v), size: 6.5, bold: false, color: ReportBuilder.dim, align: .right)
        }
        let slot: Double = cw / Double(rows.count)
        for (i, r) in rows.enumerated() {
            let g: Double = r.grade ?? 0
            let cx: Double = x0 + slot * (Double(i) + 0.5)
            let bh: Double = (bottom - top) * g / 10
            pdf.fillRect(cx - min(slot * 0.32, 26), bottom - bh, min(slot * 0.64, 52), bh, RaceProfilePdfWriter.gradeColor(g))
            pdf.text(cx, bottom - bh - 10, RaceProfileText.grade(g), size: 7.5, bold: true, color: ReportBuilder.ink, align: .center)
            pdf.text(cx, bottom + 6, label(r), size: 6.2, bold: false, color: ReportBuilder.dim, align: .center)
        }
        y += h + 10
    }

    /// Position in each sector against the metres to the finish (front at the top), one line per race.
    func trajectoryChart(_ races: [RaceProfileRace]) {
        let rows: [RaceProfileRace] = races.filter { $0.path.count >= 2 }
        guard !rows.isEmpty else { return }
        let maxM: Double = rows.flatMap { $0.path.map { $0.toFinishM } }.max() ?? 0
        let maxP: Int = max(2, rows.flatMap { $0.path.map { $0.position } }.max() ?? 2)
        guard maxM > 0 else { return }
        let h: Double = 170
        ensure(h + 40)
        pdf.text(m, y, "TRAYECTORIA: POSICIÓN EN CADA PARCIAL HASTA LA META (ARRIBA = DELANTE)", size: 8, bold: true, color: ReportBuilder.dim)
        y += 13
        pdf.fillRect(m, y, w, h, ReportBuilder.panel)
        let x0: Double = m + 24
        let cw: Double = w - 36
        let top: Double = y + 12
        let bottom: Double = y + h - 24
        func px(_ mm: Double) -> Double { x0 + cw * (1 - mm / maxM) }
        func py(_ p: Int) -> Double { top + (bottom - top) * Double(p - 1) / Double(max(1, maxP - 1)) }
        let step: Int = maxP <= 8 ? 1 : (maxP <= 16 ? 2 : 4)
        var p: Int = 1
        while p <= maxP {
            pdf.line(x0, py(p), m + w - 8, py(p), ReportBuilder.lineColor, width: 0.3)
            pdf.text(x0 - 4, py(p) - 3, "\(p)", size: 6.5, bold: false, color: ReportBuilder.dim, align: .right)
            p += step
        }
        var mm: Double = 0
        while mm <= maxM + 1 {
            pdf.text(px(mm), bottom + 6, AvoFormat.n0(mm), size: 6.2, bold: false, color: ReportBuilder.dim, align: .center)
            mm += maxM > 1600 ? 500 : 200
        }
        pdf.text(m + w - 8, bottom + 15, "metros a meta", size: 6.2, bold: false, color: ReportBuilder.dim, align: .right)
        for (k, r) in rows.enumerated() {
            let c: AvoRGB = RaceProfilePdfWriter.series[k % RaceProfilePdfWriter.series.count]
            let pts: [(x: Double, y: Double)] = r.path.sorted { $0.toFinishM > $1.toFinishM }.map { (x: px($0.toFinishM), y: py($0.position)) }
            pdf.polyline(pts, c, width: 1.4)
            for q in pts { pdf.circle(q.x, q.y, 1.5, c) }
        }
        y += h + 4
        ensure(16)
        var x: Double = m
        for (k, r) in rows.enumerated() {
            let c: AvoRGB = RaceProfilePdfWriter.series[k % RaceProfilePdfWriter.series.count]
            let t: String = label(r)
            let tw: Double = 14 + PdfDocument.measureText(t, 7.5, false) + 14
            if x + tw > m + w { y += 12; x = m; ensure(14) }
            pdf.fillRect(x, y + 1, 8, 6, c)
            pdf.text(x + 11, y, t, size: 7.5, bold: false, color: ReportBuilder.dim)
            x += tw
        }
        y += 18
    }

    func label(_ r: RaceProfileRace) -> String {
        let d: String = r.date.count >= 10 ? String(r.date.dropFirst(8).prefix(2)) + "/" + String(r.date.dropFirst(5).prefix(2)) : "—"
        return d + " " + r.hippodrome
    }

    /// One condition: title, confidence, best group, a bar per group with its average grade and the reading.
    func factor(_ f: RaceProfileFactor) {
        let groups: Int = max(1, f.groups.count)
        ensure(34 + Double(groups) * 13 + 30)
        pdf.text(m, y, f.title, size: 9.5, bold: true, color: ReportBuilder.ink)
        let conf: String
        switch f.confidence {
        case "ALTA": conf = "Confianza alta"
        case "MEDIA": conf = "Confianza media"
        case "BAJA": conf = "Pocas carreras"
        default: conf = "Sin datos"
        }
        pdf.text(m + w, y, conf, size: 7.5, bold: true,
                 color: f.confidence == "BAJA" ? RaceProfilePdfWriter.amber : (f.confidence == "ALTA" ? RaceProfilePdfWriter.green : ReportBuilder.dim),
                 align: .right)
        y += 14
        if let p = f.preferenceText {
            pdf.text(m, y, "Mejor: " + p, size: 8.5, bold: true, color: RaceProfilePdfWriter.green)
            y += 13
        }
        let lw: Double = 170
        let bw: Double = w - lw - 70
        for g in f.groups {
            let v: Double = max(0, min(10, g.mean ?? 0))
            pdf.text(m, y, g.label, size: 7.8, bold: false, color: ReportBuilder.ink)
            pdf.fillRect(m + lw, y + 1, bw, 7, ReportBuilder.panel)
            pdf.fillRect(m + lw, y + 1, bw * v / 10, 7, RaceProfilePdfWriter.gradeColor(g.mean))
            pdf.text(m + lw + bw + 8, y, RaceProfileText.grade(g.mean) + "  (\(g.races))", size: 7.8, bold: true, color: ReportBuilder.ink)
            y += 13
        }
        paragraph(f.reading, size: 8, color: ReportBuilder.dim)
        y += 6
    }

    // ------------------------------------------------------------------ document
    func build() -> Data {
        let r: RaceProfileResult = d.result
        header()

        title("Nota media en carrera", keep: 110)
        tiles([
            ("Nota media", RaceProfileText.grade(r.meanGrade), "de 1 a 10"),
            ("Carreras con nota", "\(r.graded) de \(r.races)", nil),
            ("Últimas 3", RaceProfileText.grade(r.last3), r.before.map { "anteriores " + RaceProfileText.grade($0) }),
            ("Tendencia", RaceProfileText.trend(r.trend), nil),
        ])

        title("Qué dicen sus carreras")
        bullets(r.conclusions)
        if !r.warnings.isEmpty { bullets(r.warnings, size: 8, dot: RaceProfilePdfWriter.amber) }

        title("Gráficas", keep: 170)
        gradeChart(r.perRace)
        trajectoryChart(r.perRace)

        title("En qué condiciones corre mejor")
        for f in r.factors { factor(f) }

        title("Carreras")
        let rows: [RaceProfileRace] = Array(r.perRace.reversed())
        table(["Nota", "Fecha", "Carrera", "Hipódromo", "Dist.", "Pista", "Ritmo", "Colocación", "Últ. 600", "Preparación", "Puesto"],
              [0.6, 0.9, 2.0, 1.1, 0.7, 1.0, 1.1, 1.2, 0.9, 1.2, 0.7],
              rows.map { (x: RaceProfileRace) -> [String] in
                  [RaceProfileText.grade(x.grade), x.date, x.name, x.hippodrome,
                   x.distanceM.map { AvoFormat.n0($0) + " m" } ?? "—",
                   RaceGoing(rawValue: x.going)?.spanish ?? "Sin dato",
                   RaceProfileText.pace(x.pace),
                   RaceProfileText.style(x.style) + (x.gained600.map { $0 > 0 ? " +\($0)" : ($0 < 0 ? " \($0)" : "") } ?? ""),
                   x.last600S.map { RaceFormat.seconds($0) } ?? "—",
                   RaceProfileText.prep(x.prepGroup),
                   x.place.map { "\($0).º/\(x.field)" } ?? "—"]
              },
              colors: rows.map { $0.grade == nil ? nil : RaceProfilePdfWriter.gradeColor($0.grade) })
        paragraph("Nota 1–10: 40 % puesto, 35 % segundos al ganador y 25 % últimos 600 m frente a todos los participantes. "
                  + "Ritmo y colocación salen de los parciales del PDF de cada carrera; la preparación, de los entrenamientos del caballo en este iPad.",
                  size: 7.5, color: ReportBuilder.dim)
        return pdf.save()
    }
}
