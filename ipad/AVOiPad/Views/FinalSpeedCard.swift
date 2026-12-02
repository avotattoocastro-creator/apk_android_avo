import SwiftUI

/// Velocidad final relativa (VF1–VF3; motor 2.0.0-dev45) en la historia del caballo: cómo terminó su trabajo rápido más
/// veloz frente a su media y frente a su propio par en trabajos comparables. Sin calibrar: no cambia el estado.
struct FinalSpeedCard: View {
    let fs: TrainingFinalSpeed

    var body: some View {
        AvoCard(title: "Velocidad final",
                subtitle: "Final del trabajo rápido frente a su media y a su propio par · sin calibrar, informativo") {
            if !fs.available {
                AvoNoData(text: fs.reason.isEmpty ? "Sin trabajos rápidos con velocidad final" : KbText.sentence(fs.reason))
            } else {
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 170), spacing: 10)], spacing: 10) {
                    AvoMetric(label: "Trabajo de referencia", value: fs.effortText,
                              caption: (fs.lastDate.isEmpty ? "" : dateText(fs.lastDate) + " · ") + (fs.surface.isEmpty ? "superficie sin anotar" : fs.surface.lowercased())
                                  + (fs.geometryText.map { " · " + $0.lowercased() } ?? ""))
                    ForEach(fs.pars) { (p: FinalSpeedPar) in
                        AvoMetric(label: p.title, value: p.valueText, caption: p.parText + " · " + p.clsText,
                                  accent: p.cls == "POR_DEBAJO" ? Avo.warn : Avo.text)
                    }
                }
                if !fs.marks.isEmpty {
                    Divider().overlay(Avo.line)
                    ForEach(fs.marks) { (m: FinalSpeedMark) in
                        VStack(alignment: .leading, spacing: 2) {
                            Text(dateText(m.date) + " · " + KbText.sentence(m.text)).font(.footnote)
                                .fixedSize(horizontal: false, vertical: true)
                            Text(m.evidence).font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                        }
                    }
                }
                ForEach(Array(fs.notes.enumerated()), id: \.offset) { (n: (offset: Int, element: String)) in
                    Text(KbText.sentence(n.element)).font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                }
                Text("100 % = terminó a su velocidad media; menos de 100 % = aflojó al final. Depende de lo que pidió el jinete. Sin calibrar; no cambia el estado del caballo.")
                    .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
        }
        .accessibilityIdentifier("history.finalspeed")
    }

    private func dateText(_ iso: String) -> String {
        let p = iso.split(separator: "-")
        return p.count == 3 ? "\(p[2])/\(p[1])" : iso
    }
}
