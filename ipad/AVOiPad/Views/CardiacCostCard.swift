import Charts
import SwiftUI

/// Coste cardíaco (CC1; motor 2.0.0-dev56) en la historia del caballo: cuántos latidos gasta por km al trote, a canter y a
/// galope medio frente a lo habitual a la misma velocidad. Tendencia propia sin calibrar: no cambia el estado.
struct CardiacCostCard: View {
    let cost: TrainingCardiacCost

    var body: some View {
        AvoCard(title: "Pulso a la misma velocidad",
                subtitle: "Latidos por km en trabajo suave · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                ForEach(cost.bands) { (b: CardiacCostBand) in
                    AvoMetric(label: b.title, value: b.valueText, caption: b.caption,
                              accent: b.state == "SUBE_SOSTENIDO" ? Avo.warn : Avo.text)
                }
            }
            if let m = cost.main, m.series.count >= 3 {
                chart(m)
            }
            if !cost.text.isEmpty {
                Text(cost.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Solo se compara con sesiones de la misma superficie, terreno, temperatura y velocidad parecidas. No cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.cardiaccost")
    }

    private func chart(_ m: CardiacCostBand) -> some View {
        Chart(m.series) { (p: CardiacCostPoint) in
            LineMark(x: .value("Sesión", p.index + 1), y: .value("Latidos/km", p.adjusted))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Sesión", p.index + 1), y: .value("Latidos/km", p.adjusted))
                .foregroundStyle(Avo.text)
        }
        .chartYScale(domain: .automatic(includesZero: false))
        .frame(height: 120)
        .accessibilityLabel("Latidos por km " + m.title.lowercased() + " en las últimas sesiones comparables")
    }
}
