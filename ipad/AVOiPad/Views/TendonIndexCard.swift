import SwiftUI

/// Índice tendinoso (motor 2.0.0-dev50) en la historia del caballo: factores del tendón flexor presentes, banda por
/// recuento y orden de revisión tendón/hueso por raza. Sin calibrar: no cambia el estado y no es una predicción.
struct TendonIndexCard: View {
    let tendon: TrainingTendonIndex

    var body: some View {
        AvoCard(title: "Tendón",
                subtitle: tendon.orderText + " · sin calibrar, informativo") {
            AvoMetric(label: "Factores del tendón", value: tendon.bandText, caption: tendon.missingText,
                      accent: tendon.band == "ALTA" ? Avo.warn : Avo.text)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 8)], alignment: .leading, spacing: 8) {
                ForEach(tendon.factors, id: \.id) { f in
                    VStack(alignment: .leading, spacing: 2) {
                        HStack {
                            Text(f.name).font(.caption.weight(.semibold)).foregroundStyle(Avo.text)
                            Spacer()
                            Text(f.stateText).font(.caption.weight(.semibold))
                                .foregroundStyle(f.state == "PRESENTE" ? Avo.warn : Avo.textDim)
                        }
                        Text(f.text).font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
                    }
                }
            }
            Text("Recuento de factores publicados, sin pesos. Sin calibrar con la cuadra: no cambia el estado del caballo y no es una predicción.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.tendon")
    }
}
