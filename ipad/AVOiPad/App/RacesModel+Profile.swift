import Foundation

/// «Análisis de carreras» (trainer's sketch 28/11/2026): grade 1–10 of each race and profile of the horse by conditions,
/// computed by the engine (AVO Race Profile 1.0.0, `avo_eq_race_profile`). Cached until the races or the trainings of the
/// horse change. Core/RaceProfile.swift builds the input and reads the answer.
extension RacesModel {
    /// Trainings of the horse for the preparation before each race (demonstration sessions only for demonstration races).
    func profileTrainings(horse code: String, includeDemo: Bool) -> [RaceProfileTraining] {
        app.sessions.compactMap { (s: SessionItem) -> RaceProfileTraining? in
            guard let c = s.horseCode, c.caseInsensitiveCompare(code) == .orderedSame, let d = s.start else { return nil }
            if s.isSynthetic && !includeDemo { return nil }
            return RaceProfileTraining(date: d, distanceKm: s.distanceKmValue, maxSpeedKmh: s.maxSpeedKmh,
                                       best200S: s.engine?.trackWork.sessionBest200S)
        }
    }

    /// Profile of all the races of one horse of the Cuadra (nil while it has no races).
    func profile(horse code: String) -> (result: RaceProfileResult?, error: String) {
        let list: [Race] = racesOf(horse: code)
        if list.isEmpty { return (nil, "") }
        let demo: Bool = list.allSatisfy { $0.isDemo }
        let tr: [RaceProfileTraining] = profileTrainings(horse: code, includeDemo: demo)
        let name: String = list.first?.horseName ?? code
        return cachedProfile(cacheId: "h:" + code.uppercased(), horse: name, races: list, trainings: tr)
    }

    /// Grade 1–10 of one race (same engine result as the horse profile; a race without horse is graded alone).
    func grade(for r: Race) -> RaceProfileRace? {
        if let code = r.horseRecordCode, !code.isEmpty {
            return profile(horse: code).result?.race(r.id)
        }
        return cachedProfile(cacheId: "r:" + r.id, horse: r.horseName ?? "", races: [r], trainings: []).result?.race(r.id)
    }

    private func cachedProfile(cacheId: String, horse: String, races list: [Race], trainings tr: [RaceProfileTraining])
        -> (result: RaceProfileResult?, error: String) {
        var key: String = EquineEngine.version() + "|"
        for r in list {
            key += r.id + ":" + (r.going ?? "") + ":" + (r.ourRunnerName ?? "") + ":" + String(r.date?.timeIntervalSince1970 ?? 0) + ";"
        }
        key += "|\(tr.count):" + String(tr.map { $0.date.timeIntervalSince1970 }.max() ?? 0)
            + ":\(tr.filter { $0.best200S != nil }.count)"
        if let c = profileCache[cacheId], c.key == key { return (c.result, c.error) }
        var result: RaceProfileResult? = nil
        var errText: String = ""
        do {
            let input: String = RaceProfileInput.json(horse: horse, races: list, trainings: tr, calendar: RacesModel.madridCalendar)
            result = try RaceProfileResult.parse(try EquineEngine.raceProfile(inputJson: input))
        } catch {
            errText = error.localizedDescription
            app.log.warn("carreras", "Análisis de carreras: " + errText, error)
        }
        profileCache[cacheId] = (key, result, errText)
        return (result, errText)
    }

    /// «Informe PDF» of the «Análisis de carreras» (trainer's sketch 28/11/2026), saved in exportaciones/.
    func exportProfilePdf(horse code: String, name: String) throws -> ExportedFile {
        let p = profile(horse: code)
        guard let r = p.result else {
            throw AvoError.invalidOperation(p.error.isEmpty ? "Sin carreras de \(name)." : "El motor no pudo analizar las carreras: " + p.error)
        }
        let dir: String = AvoFiles.join(app.paths.root, "exportaciones")
        AvoFiles.ensureDir(dir)
        var horse: String = ExportNaming.clean(name)
        if horse.isEmpty { horse = "Caballo" }
        let file: String = horse + "_" + AvoTime.text(Date(), "yyyy-MM-dd") + "_Analisis-de-carreras.pdf"
        let path: String = AvoFiles.join(dir, file)
        try AvoFiles.writeAtomic(ReportBuilder.raceProfilePdf(RaceProfilePdfData(horseName: name, result: r)), to: path)
        app.log.info("carreras", "Informe PDF del análisis de carreras: " + file)
        app.scheduleDocumentsSync()
        return ExportedFile(id: path + "|" + String(Date().timeIntervalSince1970), url: URL(fileURLWithPath: path),
                            name: file, kind: .pdf, time: MadridTime.format(Date(), "dd/MM/yyyy HH:mm"))
    }
}
