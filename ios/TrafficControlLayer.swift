import MapboxMaps
import UIKit

final class TrafficControlLayer {
  private static let identifier = "rnmbn-traffic-controls"
  private static let vehicleLayers = ["puck-model-layer", "puck"]

  private weak var mapView: MapView?
  private var drawnPassed: Int?

  var isVisible = false {
    didSet { if isVisible != oldValue { invalidate() } }
  }

  var controls: [RNMBNTrafficControl] = [] {
    didSet { invalidate() }
  }

  init(mapView: MapView) {
    self.mapView = mapView
  }

  func styleDidLoad() {
    drawnPassed = nil
  }

  func draw(passed: Int) {
    guard isVisible, !controls.isEmpty, passed != drawnPassed, let map = mapView?.mapboxMap else { return }
    do {
      if map.layerExists(withId: Self.identifier) {
        try map.setLayerProperty(for: Self.identifier, property: "filter", value: Self.ahead(of: passed))
      } else {
        try install(on: map, passed: passed)
      }
      drawnPassed = passed
    } catch {
      NSLog("[MapboxNavigation] Could not draw the traffic controls: \(error)")
    }
  }

  func remove() {
    drawnPassed = nil
    guard let map = mapView?.mapboxMap else { return }
    if map.layerExists(withId: Self.identifier) { try? map.removeLayer(withId: Self.identifier) }
    if map.sourceExists(withId: Self.identifier) { try? map.removeSource(withId: Self.identifier) }
  }

  private func invalidate() {
    remove()
  }

  private func install(on map: MapboxMap, passed: Int) throws {
    for kind in TrafficControlKind.allCases where !map.imageExists(withId: kind.imageIdentifier) {
      try map.addImage(kind.icon, id: kind.imageIdentifier)
    }
    if !map.sourceExists(withId: Self.identifier) {
      try map.addSource(
        withId: Self.identifier,
        properties: ["type": "geojson", "data": ["type": "FeatureCollection", "features": features]]
      )
    }
    let vehicle = Self.vehicleLayers.first(where: map.layerExists(withId:))
    try map.addPersistentLayer(
      with: [
        "id": Self.identifier,
        "type": "symbol",
        "source": Self.identifier,
        "minzoom": 14,
        "filter": Self.ahead(of: passed),
        "icon-image": ["get", "icon"],
        "icon-size": ["interpolate", ["linear"], ["zoom"], 14, 0.55, 17, 1],
        "icon-anchor": "bottom-left",
        "icon-offset": [6, -4],
        "icon-allow-overlap": true,
        "icon-ignore-placement": true,
        "icon-occlusion-opacity": 1,
        "icon-emissive-strength": 1
      ],
      layerPosition: vehicle.map { .below($0) }
    )
  }

  private var features: [[String: Any]] {
    controls.enumerated().compactMap { index, control in
      guard let kind = TrafficControlKind(control.kind) else { return nil }
      return [
        "type": "Feature",
        "geometry": ["type": "Point", "coordinates": [control.longitude, control.latitude]],
        "properties": ["index": index, "icon": kind.imageIdentifier]
      ]
    }
  }

  private static func ahead(of passed: Int) -> [Any] {
    [">=", ["get", "index"], passed]
  }
}
