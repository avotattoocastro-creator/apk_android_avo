import Charts
import SwiftUI

/// Carga y reparación del hueso según el modelo publicado (OB2–OB3; motor 2.0.0-dev69) en la historia del caballo. Compara
/// opciones de trabajo y descanso. Sin calibrar: no cambia el estado ni predice lesiones.
struct BoneModelCard: View {
    let bone: TrainingBoneModel

    var body: some View {
        AvoCard(title: "Hueso: carga y reparación",
                subtitle: "Modelo publicado en PSI · sin calibrar") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 170), spacing: 10)], alignment: .leading, spacing: 10) {
                AvoMetric(label: "Últimos \(bone.windowDays) días", value: bone.stateTitle, caption: bone.balanceText)
                AvoMetric(label: "Índice del modelo", value: KbText.ratio(bone.index), caption: bone.rangeText)
                ForEach(bone.scenarios) { (s: BoneScenario) in
                    AvoMetric(label: s.title, value: s.valueText, caption: "Índice " + KbText.ratio(s.index))
                }
            }
            if bone.weeks.count >= 3 {
                Chart(bone.weeks) { (p: BoneWeek) in
                    LineMark(x: .value("Semana", p.number), y: .value("Índice", p.index))
                        .foregroundStyle(Avo.text)
                }
                .frame(height: 120)
                .accessibilityLabel("Índice del modelo por semana")
            }
            ForEach(Array(bone.notes.enumerated()), id: \.offset) { (n: (offset: Int, element: String)) in
                Text(KbText.sentence(n.element)).font(.caption).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
            }
            Text("Sirve para comparar opciones de trabajo y descanso. Si acumula daño de forma firme, el caballo pasa a VIGILAR. No predice lesiones.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.bonemodel")
    }
}
