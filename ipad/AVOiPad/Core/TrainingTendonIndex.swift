import Foundation

/// Índice tendinoso heurístico en la historia (motor 2.0.0-dev50, TRAINING 1.14.0, KB-1 1.41.0): bloque
/// «estado.indice_tendinoso» de «avo-training-analysis». Siete factores del tendón flexor (edad, vuelta tras descanso,
/// antecedente, suelo firme, verano, ecografía y final del trabajo) que salen PRESENTE / AUSENTE / SIN_DATO, una banda
/// por recuento (BAJA, MODERADA, ALTA) y el orden de presentación tendón/hueso por raza (TA1/TA2). Sin calibrar: no
/// cambia el estado y no es una predicción. Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 undecies.
struct TrainingTendonFactor: Equatable {
    var id: String
    /// PRESENTE | AUSENTE | SIN_DATO
    var state: String
    var value: Double?
    var label: String
    var text: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        id = J.str(o, "componente")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATO" : s
        value = KbText.finite(J.num(o, "valor"))
        label = J.str(o, "etiqueta")
        text = J.str(o, "texto")
    }

    /// Nombre corto para la app (sin términos clínicos).
    var name: String {
        switch id {
        case "EDAD": return "Edad"
        case "REENTRADA": return "Vuelta tras descanso"
        case "ANTECEDENTE_TFDS": return "Antecedente en el tendón"
        case "SUELO_FIRME": return "Suelo firme"
        case "VERANO": return "Verano"
        case "ECOGRAFIA_CSA": return "Ecografía del tendón"
        case "FATIGA_SESION": return "Final del último rápido"
        default: return id
        }
    }

    var stateText: String {
        switch state {
        case "PRESENTE": return "Sí"
        case "AUSENTE": return "No"
        default: return "Sin dato"
        }
    }
}

struct TrainingTendonIndex: Equatable {
    var present: Bool
    var active: Bool
    var level: String
    var validated: Bool
    var breed: String
    var ageYears: Int?
    var factors: [TrainingTendonFactor]
    var presentCount: Int
    var evaluable: Int
    var unknown: Int
    /// BAJA | MODERADA | ALTA | SIN_DATOS_SUFICIENTES | ""
    var band: String
    var bandMax: String
    /// TA1 | TA2 | ""
    var orderRule: String
    /// ["TENDON", "HUESO"] o ["HUESO", "TENDON"]
    var order: [String]
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        breed = J.str(o, "raza")
        ageYears = J.num(o, "edad_anos").map { J.int($0) }
        factors = J.objs(o, "componentes").map { TrainingTendonFactor($0) }
        presentCount = J.int(J.num(o, "presentes") ?? 0)
        evaluable = J.int(J.num(o, "evaluables") ?? 0)
        unknown = J.int(J.num(o, "sin_dato") ?? 0)
        band = J.str(o, "banda")
        bandMax = J.str(o, "banda_maxima_posible")
        let op = J.obj(o, "orden_presentacion")
        orderRule = J.str(op, "regla")
        order = J.arr(op, "orden").compactMap { $0 as? String }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    var available: Bool { present && active && !factors.isEmpty }

    static func bandWord(_ b: String) -> String {
        switch b {
        case "BAJA": return "Baja"
        case "MODERADA": return "Moderada"
        case "ALTA": return "Alta"
        case "SIN_DATOS_SUFICIENTES": return "Pocos datos"
        default: return KbText.noData
        }
    }

    /// «Alta · 3 de 7 factores».
    var bandText: String {
        guard !band.isEmpty else { return KbText.noData }
        return TrainingTendonIndex.bandWord(band) + " · \(presentCount) de \(evaluable) " + (evaluable == 1 ? "factor" : "factores")
    }

    /// «Podría llegar a Alta: faltan 4 datos» o nil si no cambia.
    var missingText: String? {
        guard unknown > 0, !bandMax.isEmpty, bandMax != band else { return nil }
        return "Podría llegar a " + TrainingTendonIndex.bandWord(bandMax) + ": faltan \(unknown) " + (unknown == 1 ? "dato" : "datos")
    }

    /// TA1: en árabes se mira primero el tendón.
    var tendonFirst: Bool { order.first == "TENDON" }

    var orderText: String {
        tendonFirst ? "En árabes se revisa primero el tendón y después el hueso"
                    : "En PSI se revisa primero el hueso y después el tendón"
    }
}
