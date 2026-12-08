import SwiftUI

/// Going y estado del terreno (motor 2.0.0-dev53) en la historia del caballo: si una zancada más corta la explica la
/// pista blanda (GO2), de dónde sale el going (GO3) y si una mejora vino del suelo firme (GO4). Sin calibrar.
struct GoingCard: View {
    let going: TrainingGoing

    var body: some View {
        AvoCard(title: "Terreno",
                subtitle: "¿Es el caballo o es la pista? · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 8)], alignment: .leading, spacing: 8) {
                AvoMetric(label: "Going del último trabajo", value: going.goingText,
                          caption: going.go3Warn ? "El oficial acierta ≈ 1 de cada 2 veces" : going.sessionDate,
                          accent: going.go3Warn ? Avo.warn : Avo.text)
                AvoMetric(label: "Zancada y terreno", value: going.go2Value, caption: going.go2Caption,
                          accent: going.go2State == "PERSISTE_TRAS_AJUSTE" ? Avo.warn : Avo.text)
                AvoMetric(label: "Velocidad final y suelo", value: going.go4Value, caption: going.go4Caption,
                          accent: going.go4State == "MEJORA_EN_FIRME" ? Avo.warn : Avo.text)
            }
            ForEach([going.go2Text, going.go3Text, going.go4Text].filter { !$0.isEmpty }, id: \.self) { t in
                Text(t).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            Text("En blando el caballo da más zancadas a igual velocidad; en firme corre más con más carga. No es una predicción.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.going")
    }
}
