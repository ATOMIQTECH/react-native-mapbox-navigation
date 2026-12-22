import CoreLocation
@_spi(Experimental) import MapboxMaps
import UIKit

final class VehicleLayer {
  private enum Identifier {
    static let flatLayer = "puck"
    static let modelLayer = "puck-model-layer"
    static let modelSource = "puck-model-source"
    static let model = "puck-model"
    static let topImage = "rnmbn-vehicle-top"
    static let bearingImage = "rnmbn-vehicle-bearing"
    static let shadowImage = "rnmbn-vehicle-shadow"
  }

  private static let immediate: [String: Any] = ["duration": 0, "delay": 0]

  private weak var mapView: MapView?
  private var isInstalled = false

  var appearance: PuckType? {
    didSet {
      remove()
    }
  }

  init(mapView: MapView, appearance: PuckType?) {
    self.mapView = mapView
    self.appearance = appearance
  }

  func move(to coordinate: CLLocationCoordinate2D, heading: CLLocationDirection) {
    guard let map = mapView?.mapboxMap, let appearance else { return }
    switch appearance {
    case .puck2D(let configuration):
      moveFlat(configuration, on: map, to: coordinate, heading: heading)
    case .puck3D(let configuration):
      moveModel(configuration, on: map, to: coordinate, heading: heading)
    }
  }

  func remove() {
    guard isInstalled, let map = mapView?.mapboxMap else { return }
    isInstalled = false
    for layer in [Identifier.flatLayer, Identifier.modelLayer] where map.layerExists(withId: layer) {
      try? map.removeLayer(withId: layer)
    }
    if map.sourceExists(withId: Identifier.modelSource) {
      try? map.removeSource(withId: Identifier.modelSource)
    }
    for image in [Identifier.topImage, Identifier.bearingImage, Identifier.shadowImage]
    where map.imageExists(withId: image) {
      try? map.removeImage(withId: image)
    }
  }

  private func moveFlat(
    _ configuration: Puck2DConfiguration,
    on map: MapboxMap,
    to coordinate: CLLocationCoordinate2D,
    heading: CLLocationDirection
  ) {
    let pose: [String: Any] = [
      "location": [coordinate.latitude, coordinate.longitude, 0],
      "bearing": heading
    ]
    if isInstalled, map.layerExists(withId: Identifier.flatLayer) {
      try? map.setLayerProperties(for: Identifier.flatLayer, properties: pose)
      return
    }

    var properties: [String: Any] = [
      "id": Identifier.flatLayer,
      "type": "location-indicator",
      "location-transition": Self.immediate,
      "bearing-transition": Self.immediate,
      "location-indicator-opacity": configuration.opacity,
      "location-indicator-opacity-transition": Self.immediate
    ]
    let images = [
      ("top", Identifier.topImage, configuration.topImage ?? Puck2DConfiguration.makeDefault().topImage),
      ("bearing", Identifier.bearingImage, configuration.bearingImage),
      ("shadow", Identifier.shadowImage, configuration.shadowImage)
    ]
    let scale = Self.styleValue(of: configuration.scale) ?? 1.0
    for (name, identifier, image) in images {
      guard let image else { continue }
      try? map.addImage(image, id: identifier)
      properties["\(name)-image"] = identifier
      properties["\(name)-image-size"] = scale
    }
    properties.merge(pose) { $1 }
    install { try map.addPersistentLayer(with: properties, layerPosition: configuration.layerPosition) }
  }

  private func moveModel(
    _ configuration: Puck3DConfiguration,
    on map: MapboxMap,
    to coordinate: CLLocationCoordinate2D,
    heading: CLLocationDirection
  ) {
    var model = configuration.model
    var orientation = model.orientation ?? []
    if orientation.count != 3 { orientation = [0, 0, 0] }
    orientation[2] += heading
    model.id = Identifier.model
    model.position = [coordinate.longitude, coordinate.latitude]
    model.orientation = orientation
    var source = ModelSource(id: Identifier.modelSource)
    source.models = [model]

    if map.sourceExists(withId: Identifier.modelSource) {
      try? map.setSourceProperties(for: Identifier.modelSource, properties: source.jsonObject())
    } else {
      try? map.addSource(source)
    }
    guard !isInstalled || !map.layerExists(withId: Identifier.modelLayer) else { return }

    var layer = ModelLayer(id: Identifier.modelLayer, source: Identifier.modelSource)
    layer.modelType = .constant(.locationIndicator)
    layer.modelScale = configuration.modelScale
    layer.modelRotation = configuration.modelRotation
    layer.modelOpacity = configuration.modelOpacity
    layer.modelCastShadows = configuration.modelCastShadows
    layer.modelReceiveShadows = configuration.modelReceiveShadows
    layer.modelScaleMode = configuration.modelScaleMode
    layer.modelEmissiveStrength = configuration.modelEmissiveStrength
    layer.modelElevationReference = configuration.modelElevationReference
    layer.slot = configuration.slot
    install { try map.addPersistentLayer(layer, layerPosition: configuration.layerPosition) }
  }

  private static func styleValue(of value: Value<Double>?) -> Any? {
    switch value {
    case .constant(let number): return number
    case .expression(let expression):
      guard let encoded = try? JSONEncoder().encode(expression) else { return nil }
      return try? JSONSerialization.jsonObject(with: encoded)
    case nil: return nil
    }
  }

  private func install(_ add: () throws -> Void) {
    do {
      try add()
      isInstalled = true
    } catch {
      isInstalled = false
    }
  }
}
