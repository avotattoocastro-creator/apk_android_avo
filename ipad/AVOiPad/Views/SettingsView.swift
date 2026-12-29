import SwiftUI
import UniformTypeIdentifiers

/// «Configuración» (trainer's sketch 13/11/2026): appearance (dark / light), maintenance of the trainings stored on the
/// iPad (moved here from «Entrenamientos») and access to the AVO server.
struct SettingsView: View {
    @Environment(AppModel.self) private var app

    var body: some View {
        SettingsContent(model: app.trainingList)
    }
}

private struct SettingsContent: View {
    @Environment(AppModel.self) private var app
    @Bindable var model: TrainingListModel
    @AppStorage(AvoAppearance.key) private var appearance: String = AvoAppearance.dark.rawValue
    @State private var cascoSheet = false

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 16) {
                AvoPageTitle(title: "Configuración", subtitle: "Mantenimiento de los entrenamientos del iPad y conexiones")
                AvoCard(title: "Apariencia", subtitle: "Colores de toda la app; se aplica al momento") {
                    Picker("Modo", selection: $appearance) {
                        ForEach(AvoAppearance.allCases) { (m: AvoAppearance) in
                            Label(m.title, systemImage: m == .dark ? "moon.fill" : "sun.max.fill").tag(m.rawValue)
                        }
                    }
                    .pickerStyle(.segmented)
                    .frame(maxWidth: 360)
                    .accessibilityIdentifier("settings.appearance")
                }
                ReleaseSettingsCard()
                AvoCard(title: "Entrenamientos en el iPad",
                        subtitle: "Recuperar archivos, buscar en carpetas y copiar a la carpeta AVO Horse de Archivos") {
                    VStack(alignment: .leading, spacing: 10) {
                        settingButton("arrow.triangle.2.circlepath", "Buscar entrenamientos perdidos",
                                      "Revisa el iPad y recupera los .avo / .avr que no están en la lista", primary: true) {
                            Task { @MainActor in await model.scanDevice() }
                        }
                        .disabled(model.scanning || app.busy)
                        .accessibilityIdentifier("settings.recover")
                        settingButton("folder.badge.questionmark", "Buscar en una carpeta…",
                                      "Elige una carpeta y se importan sus entrenamientos, sin duplicados") {
                            model.pickingFolder = true
                        }
                        .disabled(model.scanning || app.busy)
                        settingButton("square.and.arrow.up.on.square", "Exportar \(app.sessions.count) a AVO Horse",
                                      "Un .avo por entrenamiento en Archivos › En mi iPad › AVO Horse") {
                            Task { @MainActor in await app.exportTrainingsAndReport(app.sessions) }
                        }
                        .disabled(app.sessions.isEmpty || app.busy)
                        .accessibilityIdentifier("settings.export")
                        settingButton("externaldrive.badge.checkmark", "Copiar todo a AVO Horse",
                                      "Copia de seguridad de todos los archivos del iPad") {
                            Task { @MainActor in await app.syncDocumentsAndReport() }
                        }
                        .disabled(app.busy)
                        .accessibilityIdentifier("settings.syncDocs")
                        if model.scanning || !model.scanStatus.isEmpty {
                            HStack(spacing: 6) {
                                if model.scanning { ProgressView().controlSize(.mini) }
                                Text(model.scanStatus).font(.caption).foregroundStyle(Avo.cyan).lineLimit(3)
                            }
                        }
                    }
                }
                AemetKeyCard()
                AvoCard(title: "Reloj y conexiones", subtitle: "Reloj de pecho, geocercas y servidor") {
                    VStack(alignment: .leading, spacing: 10) {
                        settingButton("wifi", "Reloj Wi-Fi", "Descargar los entrenamientos del reloj de pecho (Wi-Fi o Bluetooth)") {
                            app.page = .watchWifi
                        }
                        .accessibilityIdentifier("nav.WatchWifi")
                        settingButton("flag", "Geocercas y líneas", "Zonas de la pista y líneas de salida y meta") {
                            app.page = .geofences
                        }
                        .accessibilityIdentifier("nav.Geofences")
                        settingButton("lightbulb.led", "Configuración del casco", "Brillo, colores, toques y apagado del casco V5 (Bluetooth)") {
                            cascoSheet = true
                        }
                        .accessibilityIdentifier("nav.CascoConfig")
                        settingButton("server.rack", "Servidor AVO", "Panel web y descarga HTTPS de .avo") {
                            app.page = .server
                        }
                        .accessibilityIdentifier("nav.Server")
                    }
                }
            }
            .padding(20)
            .frame(maxWidth: 820, alignment: .leading)
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .background(Avo.bg)
        .accessibilityIdentifier("page.settings")
        .sheet(isPresented: $cascoSheet) { CascoConfigSheet() }
        .fileImporter(isPresented: $model.pickingFolder, allowedContentTypes: [UTType.folder], allowsMultipleSelection: false) { result in
            switch result {
            case .success(let urls):
                if let u = urls.first { Task { @MainActor in await model.scanFolder(u) } }
            case .failure(let error):
                app.fail(error)
            }
        }
        .sheet(isPresented: Binding(get: { model.report != nil }, set: { if !$0 { model.report = nil } })) {
            if let r = model.report {
                TrainingRecoverySheet(report: r) { model.report = nil }
                    .avoColorScheme()
            }
        }
    }

    private func settingButton(_ icon: String, _ title: String, _ caption: String, primary: Bool = false,
                               perform: @escaping () -> Void) -> some View {
        Button(action: perform) {
            HStack(spacing: 14) {
                ZStack {
                    Circle().fill(primary ? Avo.red : Avo.redSoft).frame(width: 38, height: 38)
                    Image(systemName: icon).font(.system(size: 15)).foregroundStyle(primary ? Avo.text : Avo.redLight)
                }
                VStack(alignment: .leading, spacing: 2) {
                    Text(title).font(.callout.weight(.semibold)).foregroundStyle(Avo.text)
                    Text(caption).font(.caption2).foregroundStyle(Avo.textDim).lineLimit(2)
                }
                Spacer(minLength: 0)
                Image(systemName: "chevron.right").font(.caption).foregroundStyle(Avo.textDim)
            }
            .padding(.horizontal, 12).padding(.vertical, 8)
            .background(Avo.surface2, in: RoundedRectangle(cornerRadius: 8))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

/// Clave de AEMET OpenData (25/11/2026): tiempo MEDIDO en la estación oficial más cercana a la pista (Treto, Castro Urdiales).
/// Gratuita y personal (opendata.aemet.es › Obtención de API Key); se guarda en el Llavero del iPad, nunca en el código.
private struct AemetKeyCard: View {
    @State private var key: String = ""
    @State private var saved: Bool = AemetConfig.apiKey != nil

    var body: some View {
        AvoCard(title: "Tiempo medido (AEMET)",
                subtitle: saved ? "Clave guardada · los entrenamientos de las últimas 24 h muestran el tiempo medido en Treto"
                                : "Pega tu clave gratuita de opendata.aemet.es para ver el tiempo medido en vez del modelo") {
            HStack(spacing: 8) {
                SecureField(saved ? "Clave guardada (pega otra para cambiarla)" : "Clave de API de AEMET", text: $key)
                    .textFieldStyle(.roundedBorder)
                    .textInputAutocapitalization(.never)
                    .autocorrectionDisabled()
                    .frame(maxWidth: 420)
                    .accessibilityIdentifier("settings.aemetKey")
                Button("Guardar") {
                    let k: String = key.trimmingCharacters(in: .whitespacesAndNewlines)
                    if !k.isEmpty { saved = AvoKeychain.write(k, AemetConfig.keychainAccount); key = "" }
                }
                .disabled(key.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                if saved {
                    Button("Borrar", role: .destructive) { AvoKeychain.delete(AemetConfig.keychainAccount); saved = false }
                }
            }
        }
    }
}

/// Versión 1.0 oficial: modo entrenador, «Cómo funciona AVO» e informes de diagnóstico (MetricKit) para compartir.
private struct ReleaseSettingsCard: View {
    @AppStorage(AvoTrainerMode.key) private var trainerMode: Bool = false
    @State private var showHow: Bool = false
    @State private var reports: [URL] = []

    var body: some View {
        AvoCard(title: "Versión \(AvoReleaseInfo.version)", subtitle: "Modo entrenador, cómo funciona AVO y diagnóstico") {
            VStack(alignment: .leading, spacing: 12) {
                Toggle(isOn: $trainerMode) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("Modo entrenador").font(.callout.weight(.semibold)).foregroundStyle(Avo.text)
                        Text("Oculta GPS y Motor en la barra del entrenamiento y explica las pautas sin códigos. No borra nada.")
                            .font(.caption2).foregroundStyle(Avo.textDim)
                    }
                }
                .tint(Avo.red)
                .accessibilityIdentifier("settings.trainerMode")
                Button { showHow = true } label: {
                    Label("Cómo funciona AVO", systemImage: "point.3.connected.trianglepath.dotted")
                }
                .buttonStyle(.avoSecondary)
                .accessibilityIdentifier("settings.howItWorks")
                VStack(alignment: .leading, spacing: 6) {
                    Text("Informes de diagnóstico").font(.callout.weight(.semibold)).foregroundStyle(Avo.text)
                    if reports.isEmpty {
                        Text("Sin informes. Si la app se cierra o se bloquea, iOS deja aquí el informe al día siguiente.")
                            .font(.caption2).foregroundStyle(Avo.textDim)
                    } else {
                        ForEach(reports.prefix(10), id: \.self) { (u: URL) in
                            ShareLink(item: u) {
                                Label(u.lastPathComponent, systemImage: "doc.text.magnifyingglass").font(.caption)
                            }
                        }
                    }
                }
            }
        }
        .onAppear { reports = AvoDiagnostics.shared.files() }
        .fullScreenCover(isPresented: $showHow) { HowAvoWorksView { showHow = false } }
    }
}
