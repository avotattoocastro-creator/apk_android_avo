import Charts
import SwiftUI

/// Simetría de la cincha al trote (SY1; motor 2.0.0-dev76) en la historia del caballo: la última sesión frente a lo
/// habitual en la misma superficie. Indicador de la señal sin calibrar: no cambia el estado ni indica lado o extremidad.
struct SymmetryTrendCard: View {
    let trend: TrainingSymmetryTrend

    var body: some View {
        AvoCard(title: "Simetría al trote (cincha)",
                subtitle: "Frente a lo habitual del caballo · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                AvoMetric(label: "Última sesión", value: trend.stateText, caption: trend.caption,
                          accent: trend.state == "CAMBIO_PERSISTENTE" ? Avo.warn : Avo.text)
                AvoMetric(label: "Amplitud", value: TrainingSymmetryTrend.zText(trend.zAmplitude), caption: "|z| ≥ 2 se sale de lo habitual",
                          accent: Avo.text)
                AvoMetric(label: "Tiempo", value: TrainingSymmetryTrend.zText(trend.zTiming), caption: "entre los dos semitrancos",
                          accent: Avo.text)
            }
            if trend.series.filter({ $0.zAmplitude != nil }).count >= 3 {
                chart
            }
            if !trend.text.isEmpty {
                Text(trend.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Puede cambiar por la colocación de la cincha o por el suelo. Si se repite, ver al caballo trotar en recta. No cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.symmetrytrend")
    }

    private var chart: some View {
        Chart(trend.series.filter { $0.zAmplitude != nil }) { (p: SymmetryTrendPoint) in
            RuleMark(y: .value("Límite", 2)).foregroundStyle(Avo.textDim.opacity(0.4))
            RuleMark(y: .value("Límite", -2)).foregroundStyle(Avo.textDim.opacity(0.4))
            LineMark(x: .value("Sesión", p.index + 1), y: .value("z amplitud", p.zAmplitude ?? 0))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Sesión", p.index + 1), y: .value("z amplitud", p.zAmplitude ?? 0))
                .foregroundStyle(Avo.text)
        }
        .frame(height: 120)
        .accessibilityLabel("Simetría de la cincha al trote frente a lo habitual en las últimas sesiones")
    }
}
