import Charts
import SwiftUI

/// Respuesta propia a la carga (FF1; motor 2.0.0-dev78) en la historia del caballo: modelo forma–fatiga ajustado a su
/// V200. Informativo y sin calibrar: no cambia el estado ni el plan y no es una predicción de carrera. FF2 (dev79): si el
/// modelo predice mejor que la media del caballo (validación cruzada) y sus constantes propias.
struct LoadResponseCard: View {
    let resp: TrainingLoadResponse

    var body: some View {
        AvoCard(title: "Respuesta a la carga",
                subtitle: "Forma y fatiga frente a su V200 · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                AvoMetric(label: "Modelo", value: resp.stateText, caption: "\(resp.points) V200 · " + resp.sourceText,
                          accent: Avo.text)
                AvoMetric(label: "V200 prevista mañana", value: TrainingLoadResponse.speedText(resp.fitted ? resp.v200Next : nil),
                          caption: "última medida " + TrainingLoadResponse.speedText(resp.v200Last), accent: Avo.text)
                AvoMetric(label: "Más alta si afloja", value: resp.peakText, caption: "proyección sin carga, 21 días",
                          accent: Avo.text)
                if resp.cvPresent {
                    AvoMetric(label: "¿Predice mejor que su media?", value: resp.validationText,
                              caption: resp.validationCaption, accent: Avo.text)
                    AvoMetric(label: "Constantes propias (forma / fatiga)", value: resp.ownTauText,
                              caption: resp.ownApplied ? "aplicadas al modelo" : "en sombra, no se aplican", accent: Avo.text)
                }
            }
            if resp.fitted && resp.series.filter({ $0.v200 != nil }).count >= 3 {
                chart
            }
            if !resp.text.isEmpty {
                Text(resp.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Constantes de personas, no medidas en caballos. Orienta la descarga antes de una carrera; no cambia el estado ni la propuesta.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.loadresponse")
    }

    private var chart: some View {
        Chart(resp.series.filter { $0.v200 != nil }) { (p: LoadResponsePoint) in
            LineMark(x: .value("Sesión", p.index + 1), y: .value("Modelo", p.fitted ?? 0))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Sesión", p.index + 1), y: .value("V200", p.v200 ?? 0))
                .foregroundStyle(Avo.text)
        }
        .chartYScale(domain: .automatic(includesZero: false))
        .frame(height: 120)
        .accessibilityLabel("V200 medida y la del modelo de forma y fatiga en las sesiones con ECG")
    }
}
