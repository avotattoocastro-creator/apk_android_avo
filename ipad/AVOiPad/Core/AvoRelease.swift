import SwiftUI
import MetricKit

// Versión 1.0 oficial (29/11/2026): piezas comunes de la puesta a punto para App Store, a partir del estudio de mercado
// (WHOOP, Catapult, StrideSAFE, TrainingPeaks, AiM, RaceChrono, Equimetre, StableForm). Todo se AÑADE: ninguna función
// existente desaparece; lo técnico solo se oculta en el modo entrenador y vuelve al desactivarlo.

/// Modo entrenador: oculta en la barra del entrenamiento las pestañas técnicas y muestra las pautas en lenguaje del
/// entrenador en vez de códigos de regla. Por defecto apagado (la app se ve como hasta ahora).
enum AvoTrainerMode {
    static let key: String = "avo.modoEntrenador"
    /// Páginas técnicas que se ocultan en la barra del entrenamiento (siguen existiendo y se abren al desactivar el modo).
    static let technicalPages: Set<Page> = [.gps, .engine]

    static var isOn: Bool { UserDefaults.standard.bool(forKey: key) }
}

/// Nombres de las reglas y pautas del motor en lenguaje del entrenador (estudio de mercado: StrideSAFE y WHOOP explican en
/// una frase, sin códigos). El código sigue disponible en el modo técnico.
enum RuleText {
    static func friendly(_ code: String) -> String {
        let c: String = code.uppercased()
        // reglas de la base científica: el título del catálogo (misma fuente que la ficha 14)
        if KbRule.catalogue.contains(c) { return KbRule.title(c) }
        let table: [(String, String)] = [
            ("PLANIFICADOR_P1", "2–3 trabajos rápidos por semana"),
            ("PLANIFICADOR_P2", "Días lentos y un día libre"),
            ("PLANIFICADOR_P3", "Carrera prevista"),
            ("PLANIFICADOR_P4", "Vuelta lenta tras un parón"),
            ("PLANIFICADOR_P5", "Mucho rápido acumulado en 60 días"),
            ("PLANIFICADOR_P6", "Distancia del rápido según la edad"),
            ("PLANIFICADOR_P7", "Vuelta al trabajo rápido"),
            ("PLANIFICADOR_DM1", "Potro de 2 años: rápido corto y gradual"),
            ("PLANIFICADOR_DM2", "Potro: sin bloques bruscos de carga"),
            ("PLANIFICADOR_DM3", "Potro: mejor breeze que galope largo"),
            ("PLANIFICADOR_DM4", "Potro: cuidado con la fase de 700 m"),
            ("PLANIFICADOR_LIMITAR", "Un solo rápido esta semana"),
            ("PLANIFICADOR_ARABE", "Árabe: pautas adaptadas del PSI"),
            ("PLANIFICADOR_EDAD", "Falta la edad del caballo"),
            ("PLANIFICADOR_EX4", "El plan subiría el rápido de golpe"),
            ("PLANIFICADOR_EX5", "El plan mantiene mucho rápido en 60 días"),
            ("PLANIFICADOR_EX6", "El plan: frecuencia del galope o vuelta tras descanso"),
            ("PLANIFICADOR_EX8", "Si se repite esta semana, una regla saltaría"),
            ("PLANIFICADOR_EX9", "Revisar al caballo antes del rápido"),
            ("PLANIFICADOR_EX10", "La práctica de la cuadra difiere de la propuesta"),
            ("RECUPERACION_RT1", "72 h entre trabajos rápidos"),
            ("RECUPERACION_RT2", "Día suave tras el esfuerzo"),
            ("RECUPERACION_0_2MIN", "Recuperación del pulso a 2 min"),
            ("RECUPERACION_TARDIA", "Recuperación del pulso lenta"),
        ]
        for (prefix, text) in table where c == prefix { return text }
        if c.hasPrefix("KB_FATIGA_OSEA") { return KbRule.title("KB_FATIGA_OSEA_7D") }
        if c.hasPrefix("KB_SIN_RAPIDO") { return KbRule.title("KB_SIN_RAPIDO_30D") }
        return WeekPlan.ruleTitle(code)
    }

    /// Pautas con nombre y código entre paréntesis («72 h entre trabajos rápidos (RT1)»): fichas e informes PDF.
    static func labelled(_ codes: [String]) -> String {
        codes.map { (c: String) -> String in
            let f: String = friendly(c), short: String = WeekPlan.ruleTitle(c)
            return f == short ? f : "\(f) (\(short))"
        }.joined(separator: " · ")
    }

    /// Lista de pautas para mostrar: nombres del entrenador (modo entrenador) o códigos cortos (modo técnico).
    static func list(_ codes: [String], trainerMode: Bool) -> String {
        codes.map { trainerMode ? friendly($0) : WeekPlan.ruleTitle($0) }.joined(separator: " · ")
    }
}

/// Cumplimiento de un día del calendario frente a lo recomendado, con los colores que el mercado ya entiende
/// (TrainingPeaks: verde según lo previsto, ámbar distinto, rojo no hecho). AVO mantiene el rojo del entrenador para lo
/// recomendado pendiente, pero con contorno; el relleno rojo queda para «recomendado y no hecho».
enum PlanCompliance: String {
    case pending        // recomendado, aún por hacer (contorno rojo)
    case asPlanned      // hecho según lo recomendado (verde)
    case different      // hecho, pero distinto de lo recomendado (ámbar)
    case missed         // recomendado y no hecho (rojo)
    case unplanned      // hecho sin recomendación (verde apagado)

    var color: Color {
        switch self {
        case .pending, .missed: return Avo.red
        case .asPlanned, .unplanned: return Avo.ok
        case .different: return Avo.warn
        }
    }

    var title: String {
        switch self {
        case .pending: return "Recomendado"
        case .asPlanned: return "Según lo recomendado"
        case .different: return "Distinto de lo recomendado"
        case .missed: return "No hecho"
        case .unplanned: return "Hecho sin recomendación"
        }
    }

    /// Hecho frente a recomendado. `recommendedType` nil = sin recomendación; `doneType` nil = sin entrenamiento.
    static func evaluate(recommendedType: String?, doneType: String?, fastDoneM: Double? = nil, fastMaxM: Double? = nil,
                         isPast: Bool) -> PlanCompliance {
        guard let done = doneType else {
            guard let rec = recommendedType else { return .pending }
            if !isPast { return .pending }
            return rec == "LIBRE" ? .asPlanned : .missed
        }
        guard let rec = recommendedType else { return .unplanned }
        switch rec {
        case "RAPIDO":
            guard done == "RAPIDO" else { return .different }
            if let f = fastDoneM, let m = fastMaxM, f > m * 1.2 { return .different }
            return .asPlanned
        case "LIBRE":
            return .different
        default:
            return done == "RAPIDO" ? .different : .asPlanned
        }
    }
}

/// Informes de cierres, bloqueos y arranques lentos que el sistema entrega a la app (MetricKit), guardados como JSON en
/// la carpeta de la app para compartirlos desde Configuración. Así el próximo fallo no depende de buscar el .ips a mano
/// (cierre de las builds 247–252: 0x8BADF00D al arrancar).
final class AvoDiagnostics: NSObject, MXMetricManagerSubscriber {
    static let shared = AvoDiagnostics()
    private let lock = NSLock()
    private var folder: String = ""

    func start(root: String) {
        lock.lock()
        folder = AvoFiles.join(root, "diagnosticos")
        lock.unlock()
        AvoFiles.ensureDir(AvoFiles.join(root, "diagnosticos"))
        MXMetricManager.shared.add(self)
    }

    func didReceive(_ payloads: [MXDiagnosticPayload]) {
        lock.lock(); let dir: String = folder; lock.unlock()
        guard !dir.isEmpty else { return }
        let f: DateFormatter = AvoTime.formatter("yyyy-MM-dd_HHmmss")
        for (i, p) in payloads.enumerated() {
            var kinds: [String] = []
            if !(p.crashDiagnostics ?? []).isEmpty { kinds.append("cierre") }
            if !(p.hangDiagnostics ?? []).isEmpty { kinds.append("bloqueo") }
            if !(p.appLaunchDiagnostics ?? []).isEmpty { kinds.append("arranque") }
            if !(p.cpuExceptionDiagnostics ?? []).isEmpty { kinds.append("cpu") }
            if !(p.diskWriteExceptionDiagnostics ?? []).isEmpty { kinds.append("disco") }
            let name: String = "diagnostico_\(f.string(from: p.timeStampEnd))_\(i)_\(kinds.isEmpty ? "otro" : kinds.joined(separator: "-")).json"
            try? p.jsonRepresentation().write(to: URL(fileURLWithPath: AvoFiles.join(dir, name)), options: .atomic)
        }
    }

    /// Informes guardados, del más reciente al más antiguo.
    func files() -> [URL] {
        lock.lock(); let dir: String = folder; lock.unlock()
        guard !dir.isEmpty, let names = try? FileManager.default.contentsOfDirectory(atPath: dir) else { return [] }
        return names.filter { $0.hasSuffix(".json") }.sorted(by: >).map { URL(fileURLWithPath: AvoFiles.join(dir, $0)) }
    }
}

/// «Cuadra hoy» (1.0, patrón WHOOP / StableForm): un semáforo por caballo a partir de su plan de la semana. No es un
/// diagnóstico: resume lo que el planificador ya dice (limitar, vuelta al trabajo, potro, carga alta).
enum StableTodayLevel: Int, Comparable {
    case ok = 0, watch = 1, limit = 2, unknown = 3
    static func < (a: StableTodayLevel, b: StableTodayLevel) -> Bool { a.rawValue < b.rawValue }

    var color: Color {
        switch self {
        case .ok: return Avo.ok
        case .watch: return Avo.warn
        case .limit: return Avo.red
        case .unknown: return Avo.textDim
        }
    }

    var title: String {
        switch self {
        case .ok: return "Normal"
        case .watch: return "Vigilar"
        case .limit: return "Limitar"
        case .unknown: return "Sin plan"
        }
    }
}

struct StableTodayStatus: Equatable {
    var level: StableTodayLevel
    var reason: String
    /// Lo de hoy: «Hecho», o el tipo recomendado.
    var today: String
    /// «1/2» rápidos de la semana (hechos / objetivo).
    var fast: String
    /// Próximo rápido («jue 03») o «—».
    var nextFast: String

    static func from(_ plan: WeekPlan?, today day: String) -> StableTodayStatus {
        guard let p = plan, p.present, p.available else {
            // texto corto, como el resto de tarjetas (el motivo completo del motor sigue en la ficha y en el planificador)
            let why: String = plan == nil ? "Calculando el plan…" : "Faltan sesiones con GNSS para planificar"
            return StableTodayStatus(level: .unknown, reason: why, today: "—", fast: "—", nextFast: "—")
        }
        let codes: Set<String> = Set(p.notes.map { $0.rule })
        var level: StableTodayLevel = .ok
        var reason: String = "Semana según las pautas"
        let watchRules: [String] = ["PLANIFICADOR_P5", "PLANIFICADOR_DM2", "PLANIFICADOR_DM3", "PLANIFICADOR_DM4"]
        if p.limited || codes.contains("PLANIFICADOR_LIMITAR") {
            level = .limit
            reason = RuleText.friendly("PLANIFICADOR_LIMITAR")
        } else if p.phase.hasPrefix("REINCORPORACION") {
            level = .watch
            reason = p.phase == "REINCORPORACION_LENTA" ? RuleText.friendly("PLANIFICADOR_P4") : RuleText.friendly("PLANIFICADOR_P7")
        } else if let r = watchRules.first(where: { codes.contains($0) }) {
            level = .watch
            reason = RuleText.friendly(r)
        }
        let d: WeekPlanDay? = p.days.first { $0.date == day }
        let todayText: String = d.map { $0.done ? "Hecho" : $0.typeText } ?? "—"
        let next: WeekPlanDay? = p.days.first { $0.date >= day && !$0.done && $0.type == "RAPIDO" }
        let nextText: String = next.map { WeekPlan.weekdayShort($0.date) } ?? "—"
        return StableTodayStatus(level: level, reason: reason, today: todayText,
                                 fast: "\(p.fastDone)/\(p.fastTarget)", nextFast: nextText)
    }
}
