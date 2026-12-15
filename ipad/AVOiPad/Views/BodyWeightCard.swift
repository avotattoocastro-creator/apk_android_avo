import SwiftUI

/// Peso corporal (PE1–PE3, SO1; motor 2.0.0-dev43) en la historia del caballo: último pesaje matinal válido, desvío frente
/// a su mediana de 7 días, persistencia, transportes y, en potros, frente a su tendencia de crecimiento (SO3, dev52), y su variación habitual (PE4, dev63). Sin calibrar: no cambia el estado ni es un diagnóstico.
struct BodyWeightCard: View {
    let weight: TrainingBodyWeight

    var body: some View {
        AvoCard(title: "Peso del caballo",
                subtitle: "Pesajes matinales en ayunas · sin calibrar, informativo") {
            if !weight.available {
                AvoNoData(text: weight.reason.isEmpty ? "Sin pesajes" : KbText.sentence(weight.reason))
            } else {
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 170), spacing: 10)], spacing: 10) {
                    AvoMetric(label: "Último pesaje válido", value: weight.lastText,
                              caption: weight.lastDate.isEmpty ? "Sin pesaje válido" : dateText(weight.lastDate))
                    AvoMetric(label: "Frente a su mediana (7 d)", value: weight.deviationText,
                              caption: weight.refKg.map { "Mediana " + AvoFormat.f($0, 0) + " kg" } ?? "Faltan pesajes para la mediana")
                    AvoMetric(label: "Tendencia del peso", value: weight.gradeText, caption: weight.persistenceText,
                              accent: weight.grade == "AVISO" || weight.grade == "ALTO" ? Avo.warn : Avo.text)
                    AvoMetric(label: "Pesajes", value: "\(weight.valid) válidos",
                              caption: weight.excluded > 0 ? "\(weight.excluded) fuera (tarde, tras un rápido o un viaje)" : "Ninguno fuera")
                    if weight.growth.applies {
                        AvoMetric(label: "Frente a su crecimiento (potro)", value: weight.growth.evaluated ? weight.growth.deviationText : KbText.noData,
                                  caption: weight.growth.evaluated ? weight.growth.gradeText + " · " + weight.growth.slopeText
                                                                   : (weight.growth.reason.isEmpty ? "Faltan pesajes" : KbText.sentence(weight.growth.reason)),
                                  accent: weight.growth.grade == "AVISO" || weight.growth.grade == "ALTO" ? Avo.warn : Avo.text)
                    }
                    if weight.typicalError.present {
                        AvoMetric(label: "Variación habitual del peso", value: weight.typicalError.valueText,
                                  caption: weight.typicalError.captionText,
                                  accent: weight.typicalError.warnInNoise == true ? Avo.warn : Avo.text)
                    }
                    ForEach(weight.transports) { (t: WeightTransportInfo) in
                        AvoMetric(label: "Transporte " + dateText(t.date), value: t.text, caption: "No cuentan los 3 días siguientes")
                    }
                }
                if !weight.marks.isEmpty {
                    Divider().overlay(Avo.line)
                    ForEach(weight.marks) { (m: WeightMark) in
                        VStack(alignment: .leading, spacing: 2) {
                            Text(dateText(m.date) + " · " + KbText.sentence(m.text)).font(.footnote)
                                .foregroundStyle(m.level == "AVISO" ? Avo.warn : Avo.text)
                                .fixedSize(horizontal: false, vertical: true)
                            Text(m.evidence).font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                        }
                    }
                }
                ForEach(Array(weight.notes.enumerated()), id: \.offset) { (n: (offset: Int, element: String)) in
                    Text(KbText.sentence(n.element)).font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                }
                Text("Solo cuentan los pesajes de la mañana en ayunas, al menos 12 h después de un trabajo rápido. Cortes del 2 % y 4 % sin calibrar; no cambia el estado del caballo.")
                    .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
        }
        .accessibilityIdentifier("history.bodyweight")
    }

    private func dateText(_ iso: String) -> String {
        let p = iso.split(separator: "-")
        return p.count == 3 ? "\(p[2])/\(p[1])" : iso
    }
}
