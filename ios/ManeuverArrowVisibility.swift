@_spi(Experimental) import MapboxMaps
import MapboxNavigationUIKit

extension MapboxNavigationView {
  func navigationViewController(
    _ navigationViewController: NavigationViewController,
    willAdd layer: Layer
  ) -> Layer? {
    guard layer.id.hasPrefix("com.mapbox.navigation.arrow") else { return nil }
    if var line = layer as? LineLayer {
      line.lineDepthOcclusionFactor = .constant(0)
      return line
    }
    if var tip = layer as? SymbolLayer {
      tip.iconOcclusionOpacity = .constant(1)
      return tip
    }
    return nil
  }
}
