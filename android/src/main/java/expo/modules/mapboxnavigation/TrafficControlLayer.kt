package expo.modules.mapboxnavigation

import android.util.Log
import com.google.gson.JsonObject
import com.mapbox.bindgen.Value
import com.mapbox.geojson.Feature
import com.mapbox.geojson.FeatureCollection
import com.mapbox.geojson.Point
import com.mapbox.maps.LayerPosition
import com.mapbox.maps.MapView
import com.mapbox.maps.Style

internal class TrafficControl(val kind: TrafficControlKind, val point: Point, val distance: Double)

internal class TrafficControlLayer(private val mapView: MapView) {
  private var drawnPassed = NOTHING_DRAWN

  var isVisible = false
    set(value) {
      if (field == value) return
      field = value
      remove()
    }

  var controls: List<TrafficControl> = emptyList()
    set(value) {
      field = value
      remove()
    }

  fun styleDidLoad() {
    drawnPassed = NOTHING_DRAWN
  }

  fun draw(passed: Int) {
    if (!isVisible || controls.isEmpty() || passed == drawnPassed) return
    val style = mapView.mapboxMap.style ?: return
    val result = if (style.styleLayerExists(ID)) {
      style.setStyleLayerProperty(ID, "filter", json("""[">=", ["get", "index"], $passed]"""))
    } else {
      install(style, passed)
    }
    result.onValue { drawnPassed = passed }
      .onError { Log.w("MapboxNavigationView", "Could not draw the traffic controls: $it") }
  }

  private fun remove() {
    drawnPassed = NOTHING_DRAWN
    val style = mapView.mapboxMap.style ?: return
    if (style.styleLayerExists(ID)) style.removeStyleLayer(ID)
    if (style.styleSourceExists(ID)) style.removeStyleSource(ID)
  }

  private fun install(style: Style, passed: Int) = run {
    val density = mapView.resources.displayMetrics.density
    TrafficControlKind.entries
      .filterNot { style.hasStyleImage(it.imageId) }
      .forEach { style.addImage(it.imageId, it.icon(density)) }
    if (!style.styleSourceExists(ID)) {
      style.addStyleSource(ID, json("""{"type": "geojson", "data": ${features().toJson()}}"""))
    }
    val vehicle = VEHICLE_LAYERS.firstOrNull(style::styleLayerExists)
    style.addPersistentStyleLayer(json(layer(passed)), vehicle?.let { LayerPosition(null, it, null) })
  }

  private fun features() = FeatureCollection.fromFeatures(
    controls.mapIndexed { index, control ->
      Feature.fromGeometry(
        control.point,
        JsonObject().apply {
          addProperty("index", index)
          addProperty("icon", control.kind.imageId)
        }
      )
    }
  )

  private fun json(text: String): Value = checkNotNull(Value.fromJson(text).value)

  private fun layer(passed: Int) = """
    {
      "id": "$ID",
      "type": "symbol",
      "source": "$ID",
      "minzoom": 14,
      "filter": [">=", ["get", "index"], $passed],
      "layout": {
        "icon-image": ["get", "icon"],
        "icon-size": ["interpolate", ["linear"], ["zoom"], 14, 0.55, 17, 1],
        "icon-anchor": "bottom-left",
        "icon-offset": [6, -4],
        "icon-allow-overlap": true,
        "icon-ignore-placement": true
      },
      "paint": { "icon-occlusion-opacity": 1, "icon-emissive-strength": 1 }
    }
  """

  companion object {
    const val ID = "rnmbn-traffic-controls"
    private const val NOTHING_DRAWN = -1
    private val VEHICLE_LAYERS = listOf("mapbox-location-model-layer", "mapbox-location-indicator-layer")
  }
}
