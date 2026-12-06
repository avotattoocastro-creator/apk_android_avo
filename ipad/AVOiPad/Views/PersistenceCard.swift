import SwiftUI

/// Persistencia (motor 2.0.0-dev51) en la historia del caballo: si la bajada de zancada o de velocidad final se repite
/// en sesiones comparables seguidas y cuántas señales de sobrecarga coinciden. Sin calibrar: no es una predicción.
struct PersistenceCard: View {
    let persist: TrainingPersistence

    var body: some View {
        AvoCard(title: "¿Se repite?",
                subtitle: "Solo sube el estado si se repite en 3 trabajos comparables seguidos · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 8)], alignment: .leading, spacing: 8) {
                ForEach(persist.metrics, id: \.metric) { m in
                    AvoMetric(label: m.name, value: m.streakText, caption: m.valueText,
                              accent: m.persistent ? Avo.warn : Avo.text)
                }
                AvoMetric(label: "Señales que coinciden", value: persist.signalsText, caption: persist.signalsCaption,
                          accent: persist.coincide ? Avo.warn : Avo.text)
            }
            if !persist.so1Text.isEmpty {
                Text(persist.so1Text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("Una bajada aislada dice poco; lo que cuenta es que se repita. Sin calibrar con la cuadra: no es una predicción.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.persistence")
    }
}
