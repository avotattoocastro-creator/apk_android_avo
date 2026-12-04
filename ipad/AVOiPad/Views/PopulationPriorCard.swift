import SwiftUI

/// Prior poblacional (ES1, ES3; motor 2.0.0-dev49) en la historia del caballo: su V200 frente a la de otros caballos de su
/// raza y edad (nunca por sexo) y su pulso máximo frente a la referencia común. Sin calibrar: no cambia el estado.
struct PopulationPriorCard: View {
    let prior: TrainingPopulationPrior

    var body: some View {
        AvoCard(title: "Frente a su grupo",
                subtitle: prior.stratumText + " · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 190), spacing: 10)], spacing: 10) {
                AvoMetric(label: "V200 media", value: prior.v200Text,
                          caption: [prior.positionText, prior.referenceText, prior.shrunkText].compactMap { $0 }.joined(separator: " · ")
                            .ifEmpty(KbText.sentence(prior.v200Reason.isEmpty ? "sin referencia para su grupo" : prior.v200Reason)),
                          accent: prior.position == "BAJA" ? Avo.warn : Avo.text)
                AvoMetric(label: "Pulso máximo", value: prior.hrText, caption: prior.hrPositionText,
                          accent: prior.hrPosition == "POR_ENCIMA_DE_LO_PLAUSIBLE" ? Avo.warn : Avo.text)
            }
            Text("La referencia de V200 publicada solo existe para PSI de 2 años; para los demás grupos se usa la de la cuadra cuando se configure. No usa el sexo. Sin calibrar; no cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.populationprior")
    }
}

private extension String {
    func ifEmpty(_ s: String) -> String { isEmpty ? s : self }
}
