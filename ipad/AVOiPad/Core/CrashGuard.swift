import Foundation

/// Protección contra cierres en bucle al arrancar (29/11/2026: la app se cerraba al abrir con los datos reales del
/// usuario y no se podía usar). Antes de cada tarea delicada (leer un archivo de sesión, analizar una sesión con el motor,
/// la historia de un caballo) se anota su etiqueta en `en_curso.json`; al terminar se quita. Si la app se cierra a mitad,
/// la etiqueta queda escrita: en el siguiente arranque pasa a «sospechosa» y esa tarea NO se repite sola, así la app abre
/// y avisa de qué fue. Las sospechosas se olvidan cuando cambia la versión del motor (puede traer la corrección) o cuando
/// el usuario la repite a mano («Volver a analizar»).
enum CrashGuard {
    private struct Stored: Codable {
        var engine: String
        var tags: [String]
    }

    private static let lock = NSLock()
    private static var activePath: String = ""
    private static var suspectPath: String = ""
    private static var engine: String = ""
    private static var active: [String] = []
    private static var suspects: Set<String> = []
    /// Tareas que se cerraron en la ejecución anterior (para avisar al usuario al arrancar).
    private(set) static var newSuspects: [String] = []

    /// Al arrancar: lo que quedó «en curso» pasa a sospechoso. `engineVersion` olvida las sospechosas de otra versión.
    static func setup(root: String, engineVersion: String) {
        lock.lock(); defer { lock.unlock() }
        activePath = AvoFiles.join(root, "en_curso.json")
        suspectPath = AvoFiles.join(root, "omitidos_por_cierre.json")
        engine = engineVersion
        var stored: Stored = load(suspectPath) ?? Stored(engine: engineVersion, tags: [])
        if stored.engine != engineVersion { stored = Stored(engine: engineVersion, tags: []) }
        let left: [String] = (load(activePath)?.tags) ?? []
        newSuspects = left.filter { !stored.tags.contains($0) }
        stored.tags.append(contentsOf: newSuspects)
        suspects = Set(stored.tags)
        save(stored, suspectPath)
        active = []
        save(Stored(engine: engineVersion, tags: []), activePath)
    }

    static func isSuspect(_ tag: String) -> Bool {
        lock.lock(); defer { lock.unlock() }
        return suspects.contains(tag)
    }

    /// El usuario repite la tarea a mano: deja de estar omitida.
    static func clear(_ tag: String) {
        lock.lock(); defer { lock.unlock() }
        guard suspects.remove(tag) != nil else { return }
        save(Stored(engine: engine, tags: Array(suspects).sorted()), suspectPath)
    }

    static func begin(_ tag: String) {
        lock.lock(); defer { lock.unlock() }
        guard !activePath.isEmpty else { return }
        active.append(tag)
        save(Stored(engine: engine, tags: active), activePath)
    }

    static func end(_ tag: String) {
        lock.lock(); defer { lock.unlock() }
        guard !activePath.isEmpty else { return }
        if let i = active.firstIndex(of: tag) { active.remove(at: i) }
        save(Stored(engine: engine, tags: active), activePath)
    }

    /// Texto para el usuario de una etiqueta («motor:ID», «importar:archivo», «historia:caballo»).
    static func describe(_ tag: String) -> String {
        if tag.hasPrefix("motor:") { return "el análisis del motor de la sesión " + String(tag.dropFirst(6)) }
        if tag.hasPrefix("importar:") { return "la lectura del archivo " + String(tag.dropFirst(9)) }
        if tag.hasPrefix("historia:") { return "la historia y el planificador del caballo " + String(tag.dropFirst(9)) }
        return tag
    }

    private static func load(_ path: String) -> Stored? {
        guard let d = FileManager.default.contents(atPath: path) else { return nil }
        return try? JSONDecoder().decode(Stored.self, from: d)
    }

    private static func save(_ s: Stored, _ path: String) {
        guard let d = try? JSONEncoder().encode(s) else { return }
        // escritura atómica y sincronizada: si la app se cierra justo después, la marca ya está en disco
        try? d.write(to: URL(fileURLWithPath: path), options: .atomic)
    }
}
