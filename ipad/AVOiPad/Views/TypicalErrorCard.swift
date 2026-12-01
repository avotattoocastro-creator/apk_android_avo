import SwiftUI

/// Error típico propio (RB1, TE2, MV1; motor 2.0.0-dev46) en la historia del caballo: cuánto varía cada medida entre días
/// parecidos y desde qué cambio deja de ser ruido. Sin calibrar: no cambia el estado.
struct TypicalErrorCard: View {
    let te: TrainingTypicalError

    var body: some View {
        AvoCard(title: "Variación habitual",
                subtitle: "Cuánto cambia cada medida entre días parecidos · sin calibrar, informativo") {
            if !te.available {
                AvoNoData(text: te.reason.isEmpty ? "Sin medidas repetidas" : KbText.sentence(te.reason))
            } else {
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 190), spacing: 10)], spacing: 10) {
                    ForEach(te.metrics) { (m: TypicalErrorMetric) in
                        AvoMetric(label: m.title, value: m.teText,
                                  caption: m.mdcText + " · " + m.originText + (m.fixedText.map { " · " + $0 } ?? ""),
                                  accent: m.fixedClass == "DENTRO_DEL_RUIDO" ? Avo.warn : Avo.text)
                    }
                }
                ForEach(Array(te.notes.enumerated()), id: \.offset) { (n: (offset: Int, element: String)) in
                    Text(KbText.sentence(n.element)).font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                }
                Text("Un cambio menor que «cambio real a partir de» puede ser ruido de medida. Se calcula con 3 o más sesiones iguales en menos de 7 días. Sin calibrar; no cambia el estado del caballo.")
                    .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
        }
        .accessibilityIdentifier("history.typicalerror")
    }
}
