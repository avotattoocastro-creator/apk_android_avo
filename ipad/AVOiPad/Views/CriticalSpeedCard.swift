import Charts
import SwiftUI

/// Velocidad crítica aparente (VD2; motor 2.0.0-dev80) en la historia del caballo: la velocidad que sostiene y los metros
/// que puede ir por encima, con la mejor velocidad media por duración de las últimas semanas. Informativo y sin calibrar:
/// no cambia el estado ni el plan y no es una predicción de carrera. VD3 (dev81): clase del último trabajo frente a su D′,
/// trabajos fuertes de la semana y media del modelo por distancia. VD4 (dev82): «Reserva en la sesión», el balance de D′
/// del último trabajo con la recuperación entre rápidos (solo si el análisis lo trae).
struct CriticalSpeedCard: View {
    let cs: TrainingCriticalSpeed

    var body: some View {
        AvoCard(title: "Velocidad crítica",
                subtitle: "Mejor velocidad media por duración · aparente, sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                AvoMetric(label: "Velocidad que sostiene", value: cs.csText,
                          caption: cs.stateText + " · \(cs.fitPoints) duraciones de \(cs.sessions) sesiones", accent: Avo.text)
                AvoMetric(label: "Reserva por encima (D′)", value: cs.dPrimeText, caption: "poco repetible", accent: Avo.text)
                AvoMetric(label: "Frente a la ventana anterior", value: cs.trendText, caption: cs.trendCaption, accent: Avo.text)
                if cs.usePresent {
                    AvoMetric(label: "Último trabajo", value: cs.lastClassText, caption: cs.lastUseCaption, accent: Avo.text)
                    if cs.hasLastBalance {
                        AvoMetric(label: "Reserva en la sesión", value: cs.lastBalanceText, caption: cs.lastBalanceCaption, accent: Avo.text)
                    }
                    AvoMetric(label: "Trabajos fuertes (\(cs.strongDays) días)", value: cs.strongText,
                              caption: "fuertes o cerca de su máximo", accent: Avo.text)
                }
            }
            if !cs.modeledDistances.isEmpty {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Media del modelo por distancia (sin extrapolar)").font(.caption.weight(.semibold)).foregroundStyle(Avo.text)
                    ForEach(cs.modeledDistances) { d in
                        Text(d.rowText).font(.caption.monospacedDigit()).foregroundStyle(Avo.text)
                    }
                }
                .accessibilityIdentifier("history.criticalspeed.distances")
            }
            if cs.envelope.filter({ $0.speed != nil }).count >= 3 {
                chart
            }
            if !cs.text.isEmpty {
                Text(cs.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            ForEach(cs.marks, id: \.self) { m in
                Text("• " + m).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            if !cs.useText.isEmpty {
                Text(cs.useText).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Sale de los trabajos grabados, no de una prueba a fondo: depende de lo que se pidió al caballo. Las medias por distancia no son un tiempo de carrera. No cambia el estado ni la propuesta.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.criticalspeed")
    }

    private var chart: some View {
        Chart(cs.envelope.filter { $0.speed != nil }) { (p: CriticalSpeedPoint) in
            LineMark(x: .value("Duración (s)", p.durationS), y: .value("v media máx.", p.speed ?? 0))
                .foregroundStyle(Avo.textDim)
            PointMark(x: .value("Duración (s)", p.durationS), y: .value("v media máx.", p.speed ?? 0))
                .foregroundStyle(p.inFit ? Avo.text : Avo.textDim)
            if let c = cs.cs, cs.valid {
                RuleMark(y: .value("CS", c)).foregroundStyle(Avo.silver).lineStyle(StrokeStyle(lineWidth: 1, dash: [4, 3]))
            }
        }
        .chartYScale(domain: .automatic(includesZero: false))
        .frame(height: 120)
        .accessibilityLabel("Mejor velocidad media por duración en las últimas semanas y velocidad crítica aparente")
    }
}
