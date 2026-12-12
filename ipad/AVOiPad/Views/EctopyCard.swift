import Charts
import SwiftUI

/// Latidos adelantados (EC1; motor 2.0.0-dev58) en la historia del caballo: candidatos por 1000 latidos tras el trabajo y
/// en el galope frente a lo habitual en él. Tendencia propia sin calibrar: no cambia el estado ni es un diagnóstico.
struct EctopyCard: View {
    let ect: TrainingEctopy

    var body: some View {
        AvoCard(title: "Latidos adelantados",
                subtitle: "Frente a lo habitual en este caballo · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 10)], alignment: .leading, spacing: 10) {
                ForEach(ect.groups) { (g: EctopyGroup) in
                    AvoMetric(label: g.title, value: g.valueText, caption: g.caption,
                              accent: g.group == "RECUPERACION" && g.flagged ? Avo.warn : Avo.text)
                }
            }
            if let r = ect.recovery, r.series.count >= 3 {
                chart(r)
            }
            if !ect.text.isEmpty {
                Text(ect.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            ForEach(ect.notes, id: \.self) { n in
                Text("· " + n).font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
            Text("Se mira primero la recuperación: en pleno galope la lectura del pulso es poco fiable. Si se repite, que lo revise el veterinario. No cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.ectopy")
    }

    private func chart(_ g: EctopyGroup) -> some View {
        Chart(g.series) { (p: EctopyPoint) in
            LineMark(x: .value("Sesión", p.index + 1), y: .value("Por 1000 latidos", p.per1000))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Sesión", p.index + 1), y: .value("Por 1000 latidos", p.per1000))
                .foregroundStyle(Avo.text)
        }
        .frame(height: 110)
        .accessibilityLabel("Latidos adelantados por 1000 tras el trabajo en las últimas sesiones")
    }
}
