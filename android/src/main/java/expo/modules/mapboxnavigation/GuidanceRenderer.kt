package expo.modules.mapboxnavigation

import android.animation.ValueAnimator
import android.view.Choreographer
import android.view.View
import androidx.core.view.isVisible
import com.mapbox.common.location.Location
import com.mapbox.geojson.Point
import com.mapbox.maps.CameraOptions
import com.mapbox.maps.EdgeInsets
import com.mapbox.maps.MapView
import com.mapbox.maps.plugin.animation.camera
import com.mapbox.maps.plugin.locationcomponent.LocationConsumer
import com.mapbox.maps.plugin.locationcomponent.LocationProvider
import com.mapbox.maps.plugin.locationcomponent.location
import com.mapbox.navigation.base.route.NavigationRoute
import com.mapbox.navigation.ui.maps.puck.LocationPuckOptions
import java.util.concurrent.CopyOnWriteArraySet

internal class GuidanceRenderer(private val mapView: MapView) : LocationProvider, Choreographer.FrameCallback {
  enum class CameraMode { FOLLOWING, OVERVIEW }

  private val engine = GuidanceEngine()
  private val frame = GuidanceFrame()
  private val viewport = GuidanceViewport()
  private val consumers = CopyOnWriteArraySet<LocationConsumer>()
  private val density = mapView.resources.displayMetrics.density.toDouble()
  private val immediately: ValueAnimator.() -> Unit = { duration = 0 }
  private val trafficControls = TrafficControlLayer(mapView)
  private val deviceStrain = DeviceStrain(mapView.context) { isStrained ->
    setFrameRate(if (isStrained) STRAINED_FRAMES_PER_SECOND else FRAMES_PER_SECOND)
  }
  private var routeGeometry: String? = null
  private var vehicleStates: Map<String, Map<String, Any>>? = null
  private var cameraMode: CameraMode? = null
  private var needsDraw = true
  private var isRunning = false
  private var frameInterval = 0L
  private var lastFrameTime = 0L

  var pitch: Double? = null
  var zoom: Double? = null
  var overviewZoom: Double? = null
  var padding = EdgeInsets(0.0, 0.0, 0.0, 0.0)
  var overlaySheetHeight = 0.0
  var topBanner: View? = null
  var showsTrafficControls by trafficControls::isVisible

  val upcomingTrafficControl: Map<String, Any>?
    get() = engine.nextTrafficControl()?.let {
      mapOf(
        "type" to it.kind.id,
        "distance" to it.distance,
        "latitude" to it.point.latitude(),
        "longitude" to it.point.longitude()
      )
    }

  fun start() {
    if (isRunning) return
    isRunning = true
    mapView.location.apply {
      setLocationProvider(this@GuidanceRenderer)
      puckBearingEnabled = true
      enabled = true
    }
    deviceStrain.start()
    Choreographer.getInstance().postFrameCallback(this)
  }

  fun stop() {
    if (!isRunning) return
    isRunning = false
    deviceStrain.stop()
    cameraMode = null
    Choreographer.getInstance().removeFrameCallback(this)
    consumers.clear()
    engine.release()
  }

  fun setRoute(route: NavigationRoute) {
    val geometry = route.directionsRoute.geometry()
    if (geometry == routeGeometry) return
    routeGeometry = geometry
    engine.setRoute(route)
    trafficControls.controls = engine.trafficControls()
    needsDraw = true
  }

  fun addFix(location: Location) {
    engine.addFix(location)
  }

  fun showVehicle(states: Map<String, Map<String, Any>>) {
    if (states == vehicleStates) return
    vehicleStates = states
    if (states.isEmpty()) {
      mapView.location.locationPuck = LocationPuckOptions.Builder(mapView.context).build().activeNavigationPuck
      return
    }
    LocationPuckFactory.buildOptions(mapView.context, states) { options ->
      if (isRunning && vehicleStates === states) mapView.location.locationPuck = options.activeNavigationPuck
    }
  }

  fun takeCamera(mode: CameraMode) {
    if (cameraMode == mode) return
    mapView.camera.cancelAllAnimators()
    engine.startCamera(mapView.mapboxMap.cameraState, density)
    cameraMode = mode
    needsDraw = true
  }

  fun releaseCamera() {
    cameraMode = null
  }

  fun styleDidLoad() {
    trafficControls.styleDidLoad()
    needsDraw = true
  }

  override fun registerLocationConsumer(locationConsumer: LocationConsumer) {
    if (consumers.add(locationConsumer)) needsDraw = true
  }

  override fun unRegisterLocationConsumer(locationConsumer: LocationConsumer) {
    consumers.remove(locationConsumer)
  }

  override fun doFrame(frameTimeNanos: Long) {
    if (!isRunning) return
    Choreographer.getInstance().postFrameCallback(this)
    if (!mapView.isAttachedToWindow || mapView.width == 0) return
    if (frameTimeNanos - lastFrameTime < frameInterval * EARLIEST_FRAME) return
    lastFrameTime = frameTimeNanos
    viewport.update(
      width = mapView.width / density,
      height = mapView.height / density,
      top = maxOf(padding.top / density, topBanner?.takeIf { it.isVisible }?.let { it.bottom / density } ?: 0.0),
      left = padding.left / density,
      bottom = maxOf(padding.bottom / density, overlaySheetHeight),
      right = padding.right / density,
      pitch = pitch,
      zoom = if (cameraMode == CameraMode.OVERVIEW) overviewZoom else zoom,
      pixelRatio = density,
      overview = cameraMode == CameraMode.OVERVIEW,
      followsCamera = cameraMode != null
    )
    engine.advance(viewport, frameTimeNanos, frame)
    if (!frame.hasVehicle || !(frame.needsDraw || needsDraw)) return
    needsDraw = false

    if (frame.onRoute) trafficControls.draw(frame.passedTrafficControls)
    if (cameraMode != null && frame.hasCamera) mapView.mapboxMap.setCamera(cameraOptions())
    val position = Point.fromLngLat(frame.longitude, frame.latitude)
    for (consumer in consumers) {
      consumer.onLocationUpdated(position, options = immediately)
      consumer.onBearingUpdated(frame.heading, options = immediately)
    }
  }

  private fun setFrameRate(framesPerSecond: Int) {
    frameInterval = NANOS_PER_SECOND / framesPerSecond
    mapView.setMaximumFps(framesPerSecond)
  }

  private fun cameraOptions(): CameraOptions =
    CameraOptions.Builder()
      .center(Point.fromLngLat(frame.cameraLongitude, frame.cameraLatitude))
      .zoom(frame.cameraZoom)
      .pitch(frame.cameraPitch)
      .bearing(frame.cameraBearing)
      .padding(
        EdgeInsets(
          frame.paddingTop * density,
          frame.paddingLeft * density,
          frame.paddingBottom * density,
          frame.paddingRight * density
        )
      )
      .build()

  private companion object {
    const val FRAMES_PER_SECOND = 60
    const val STRAINED_FRAMES_PER_SECOND = 30
    const val NANOS_PER_SECOND = 1_000_000_000L
    const val EARLIEST_FRAME = 0.75
  }
}
