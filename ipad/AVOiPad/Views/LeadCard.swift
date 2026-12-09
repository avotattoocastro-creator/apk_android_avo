import SwiftUI

/// Mano de galope en curva (ML1; motor 2.0.0-dev54) en la historia del caballo: cuántas zancadas da en la mano de fuera en
/// las curvas frente a lo habitual en la misma pista y sentido. Experimental: sin validar con vídeo.
struct LeadCard: View {
    let lead: TrainingLead

    var body: some View {
        AvoCard(title: "Mano en las curvas",
                subtitle: "Experimental · sin validar con vídeo, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 8)], alignment: .leading, spacing: 8) {
                AvoMetric(label: "Mano de fuera en curva", value: lead.stateValue, caption: lead.outsideCaption,
                          accent: lead.state == "MAS_MANO_DE_FUERA" ? Avo.warn : Avo.text)
                AvoMetric(label: "Por sentido de la curva", value: lead.sidesCaption, caption: lead.directionText, accent: Avo.text)
                if let s = lead.signText {
                    AvoMetric(label: "Signo de la mano sugerido", value: s, caption: "Confírmalo con vídeo y fíjalo", accent: Avo.text)
                }
            }
            if !lead.text.isEmpty {
                Text(lead.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("En curva el caballo debería ir en la mano de dentro. No es una predicción de lesiones.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.lead")
    }
}
