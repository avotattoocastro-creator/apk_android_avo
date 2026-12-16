import Charts
import SwiftUI

/// Zancada por tramos (ZT2; motor 2.0.0-dev64) en la historia del caballo: longitud de zancada al trote y al galope frente a
/// lo habitual a la misma velocidad. Tendencia propia sin calibrar: no cambia el estado.
struct StrideTrendCard: View {
    let trend: TrainingStrideTrend

    var body: some View {
        AvoCard(title: "Zancada a la misma velocidad",
                subtitle: "Por tramos de 200 m · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                ForEach(trend.gaits) { (g: StrideTrendGait) in
                    AvoMetric(label: g.title, value: g.valueText, caption: g.caption,
                              accent: g.state == "MAS_CORTA_SOSTENIDA" ? Avo.warn : Avo.text)
                }
            }
            if let m = trend.main, m.series.count >= 3 {
                chart(m)
            }
            if !trend.text.isEmpty {
                Text(trend.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Solo se compara con sesiones de la misma superficie, terreno, jinete y velocidad parecidas. No cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.stridetrend")
    }

    private func chart(_ m: StrideTrendGait) -> some View {
        Chart(m.series) { (p: StrideTrendPoint) in
            LineMark(x: .value("Sesión", p.index + 1), y: .value("Zancada (m)", p.adjusted))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Sesión", p.index + 1), y: .value("Zancada (m)", p.adjusted))
                .foregroundStyle(Avo.text)
        }
        .chartYScale(domain: .automatic(includesZero: false))
        .frame(height: 120)
        .accessibilityLabel("Longitud de zancada " + m.title.lowercased() + " en las últimas sesiones comparables")
    }
}
