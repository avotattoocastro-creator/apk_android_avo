import SwiftUI

/// Coeficientes propios (TC5 y PC4; motor 2.0.0-dev57) en la historia del caballo: cuánto le cambian el calor la V200 y
/// el pulso a canter, y el peso o el jinete los últimos 600 m y la zancada. Informativo, sin calibrar: no corrige nada.
struct OwnCoefficientsCard: View {
    let coef: TrainingOwnCoefficients

    var body: some View {
        AvoCard(title: "Calor y jinete en este caballo",
                subtitle: "Con su propia historia · sin calibrar, informativo") {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 200), spacing: 10)], alignment: .leading, spacing: 10) {
                ForEach(coef.fits) { (f: OwnCoefficientFit) in
                    AvoMetric(label: f.title, value: f.valueText, caption: f.caption,
                              accent: f.estimated && f.coherent == false ? Avo.warn : Avo.text)
                }
            }
            ForEach(coef.riders) { (d: OwnRiderDiff) in
                Text(d.text).font(.caption).foregroundStyle(Avo.text).fixedSize(horizontal: false, vertical: true)
            }
            if let v = coef.fit("V200"), v.estimated, let r = v.lastAtRef {
                Text("Su última V200 a 15 °C sería " + AvoFormat.f(r, 2) + " m/s (solo orientativo).")
                    .font(.caption).foregroundStyle(Avo.text)
            }
            Text("Se calcula con las fichas de campo (temperatura, jinete y su peso). No corrige las comparaciones ni cambia el estado del caballo.")
                .font(.caption2).foregroundStyle(Avo.textDim).fixedSize(horizontal: false, vertical: true)
        }
        .accessibilityIdentifier("history.owncoefficients")
    }
}
