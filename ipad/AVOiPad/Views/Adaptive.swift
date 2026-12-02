import SwiftUI

// iPhone (02/12/2026): la app es universal. En ancho compacto (iPhone en vertical y la mayoría en horizontal, y el iPad en
// pantalla dividida estrecha) los paneles laterales de ancho fijo se apilan debajo del contenido principal; en el iPad todo
// sigue exactamente igual que antes.

/// HStack en ancho normal; VStack en ancho compacto.
struct AvoAdaptiveStack<Content: View>: View {
    var alignment: VerticalAlignment = .top
    var compactAlignment: HorizontalAlignment = .leading
    var spacing: CGFloat? = nil
    @ViewBuilder var content: () -> Content
    @Environment(\.horizontalSizeClass) private var sizeClass

    var body: some View {
        if sizeClass == .compact {
            VStack(alignment: compactAlignment, spacing: spacing) { content() }
        } else {
            HStack(alignment: alignment, spacing: spacing) { content() }
        }
    }
}

/// Ancho fijo en el iPad; ancho completo en compacto (con alto máximo opcional para que el panel no tape lo principal).
private struct AvoAdaptiveWidth: ViewModifier {
    let width: CGFloat
    let compactMaxHeight: CGFloat?
    @Environment(\.horizontalSizeClass) private var sizeClass

    func body(content: Content) -> some View {
        if sizeClass == .compact {
            content.frame(maxWidth: .infinity, maxHeight: compactMaxHeight)
        } else {
            content.frame(width: width)
        }
    }
}

/// Títulos de botón solo con icono en compacto (cabeceras con varios botones en una fila).
private struct AvoCompactLabels: ViewModifier {
    @Environment(\.horizontalSizeClass) private var sizeClass

    func body(content: Content) -> some View {
        if sizeClass == .compact { content.labelStyle(.iconOnly) } else { content }
    }
}

extension View {
    /// `.frame(width:)` que en iPhone ocupa todo el ancho.
    func avoWidth(_ width: CGFloat, compactMaxHeight: CGFloat? = nil) -> some View {
        modifier(AvoAdaptiveWidth(width: width, compactMaxHeight: compactMaxHeight))
    }

    /// Botones con icono y texto en el iPad; solo icono en el iPhone.
    func avoCompactLabels() -> some View { modifier(AvoCompactLabels()) }
}

/// Plataforma (para textos como «iPad · Advanced Analysis»).
enum AvoDevice {
    static var isPhone: Bool { UIDevice.current.userInterfaceIdiom == .phone }
    static var name: String { isPhone ? "iPhone" : "iPad" }
}
