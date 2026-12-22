package expo.modules.mapboxnavigation

import com.mapbox.geojson.Point
import com.mapbox.maps.MapView
import com.mapbox.maps.plugin.gestures.OnMapClickListener
import com.mapbox.maps.plugin.gestures.gestures
import com.mapbox.maps.plugin.locationcomponent.OnIndicatorPositionChangedListener
import com.mapbox.maps.plugin.locationcomponent.location
import com.mapbox.navigation.core.MapboxNavigation
import com.mapbox.navigation.core.directions.session.RoutesObserver
import com.mapbox.navigation.core.trip.session.RouteProgressObserver
import com.mapbox.navigation.ui.maps.route.line.api.MapboxRouteLineApi
import com.mapbox.navigation.ui.maps.route.line.api.MapboxRouteLineView
import com.mapbox.navigation.ui.maps.route.line.model.MapboxRouteLineApiOptions
import com.mapbox.navigation.ui.maps.route.line.model.MapboxRouteLineViewOptions
import com.mapbox.navigation.ui.maps.route.line.model.RouteLineColorResources

internal class RouteLineRenderer(
  private val navigation: MapboxNavigation,
  private val mapView: MapView,
  private val tracksTraversal: Boolean,
  colors: RouteLineColorResources
) {
  private val lines = MapboxRouteLineApi(
    MapboxRouteLineApiOptions.Builder().vanishingRouteLineEnabled(tracksTraversal).build()
  )
  private val layers = MapboxRouteLineView(
    MapboxRouteLineViewOptions.Builder(mapView.context).routeLineColorResources(colors).build()
  )
  private val tapRadius = TAP_RADIUS_DP * mapView.resources.displayMetrics.density

  private val routesObserver = RoutesObserver { update ->
    val routes = update.navigationRoutes
    val alternatives = navigation.getAlternativeMetadataFor(routes)
    lines.setNavigationRoutes(routes, navigation.currentLegIndex(), alternatives) { drawing ->
      mapView.mapboxMap.style?.let { layers.renderRouteDrawData(it, drawing) }
    }
  }

  private val progressObserver = RouteProgressObserver { progress ->
    lines.updateWithRouteProgress(progress) { update ->
      if (update.isValue) mapView.mapboxMap.style?.let { layers.renderRouteLineUpdate(it, update) }
    }
  }

  private val positionListener = OnIndicatorPositionChangedListener { position ->
    val update = lines.updateTraveledRouteLine(position)
    if (update.isValue) mapView.mapboxMap.style?.let { layers.renderRouteLineUpdate(it, update) }
  }

  private val tapListener = OnMapClickListener { point ->
    selectRoute(point)
    false
  }

  fun start() {
    mapView.mapboxMap.getStyle(layers::initializeLayers)
    navigation.registerRoutesObserver(routesObserver)
    navigation.registerRouteProgressObserver(progressObserver)
    mapView.gestures.addOnMapClickListener(tapListener)
    if (tracksTraversal) mapView.location.addOnIndicatorPositionChangedListener(positionListener)
  }

  fun stop() {
    navigation.unregisterRoutesObserver(routesObserver)
    navigation.unregisterRouteProgressObserver(progressObserver)
    mapView.gestures.removeOnMapClickListener(tapListener)
    mapView.location.removeOnIndicatorPositionChangedListener(positionListener)
    lines.cancel()
    layers.cancel()
  }

  fun setColors(colors: RouteLineColorResources) {
    mapView.mapboxMap.getStyle { style ->
      layers.updateDynamicOptions(style) { routeLineColorResources(colors) }
      redraw()
    }
  }

  fun redraw() {
    lines.getRouteDrawData { drawing ->
      mapView.mapboxMap.style?.let { layers.renderRouteDrawData(it, drawing) }
    }
  }

  private fun selectRoute(point: Point) {
    lines.findClosestRoute(point, mapView.mapboxMap, tapRadius) { closest ->
      val selected = closest.value?.navigationRoute ?: return@findClosestRoute
      if (selected == lines.getPrimaryNavigationRoute()) return@findClosestRoute
      val others = lines.getNavigationRoutes().filter { it != selected }
      navigation.setNavigationRoutes(listOf(selected) + others, navigation.currentLegIndex())
    }
  }

  private companion object {
    const val TAP_RADIUS_DP = 30f
  }
}
