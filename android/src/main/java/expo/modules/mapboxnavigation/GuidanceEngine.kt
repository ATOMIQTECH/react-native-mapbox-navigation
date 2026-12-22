package expo.modules.mapboxnavigation

import com.mapbox.common.location.Location
import com.mapbox.geojson.Point
import com.mapbox.geojson.utils.PolylineUtils
import com.mapbox.maps.CameraState
import com.mapbox.navigation.base.route.NavigationRoute

internal class GuidanceFrame {
  val values = DoubleArray(SIZE)

  val latitude get() = values[0]
  val longitude get() = values[1]
  val heading get() = values[2]
  val onRoute get() = values[6] != 0.0
  val hasVehicle get() = values[7] != 0.0
  val hasCamera get() = values[8] != 0.0
  val cameraLatitude get() = values[9]
  val cameraLongitude get() = values[10]
  val cameraZoom get() = values[11]
  val cameraPitch get() = values[12]
  val cameraBearing get() = values[13]
  val paddingTop get() = values[14]
  val paddingLeft get() = values[15]
  val paddingBottom get() = values[16]
  val paddingRight get() = values[17]
  val passedTrafficControls get() = values[18].toInt()
  val needsDraw get() = values[19] != 0.0

  private companion object {
    const val SIZE = 20
  }
}

internal class GuidanceViewport {
  val values = DoubleArray(SIZE)

  fun update(
    width: Double,
    height: Double,
    top: Double,
    left: Double,
    bottom: Double,
    right: Double,
    pitch: Double?,
    zoom: Double?,
    pixelRatio: Double,
    overview: Boolean,
    followsCamera: Boolean
  ) {
    values[0] = width
    values[1] = height
    values[2] = top
    values[3] = left
    values[4] = bottom
    values[5] = right
    values[6] = pitch ?: Double.NaN
    values[7] = zoom ?: Double.NaN
    values[8] = pixelRatio
    values[9] = if (overview) 1.0 else 0.0
    values[10] = if (followsCamera) 1.0 else 0.0
  }

  private companion object {
    const val SIZE = 11
  }
}

internal class GuidanceEngine {
  private var handle = nativeCreate()

  fun release() {
    if (handle == 0L) return
    nativeDestroy(handle)
    handle = 0L
  }

  fun setRoute(route: NavigationRoute) {
    if (handle == 0L) return
    val geometry = route.directionsRoute.geometry() ?: return
    val points = PolylineUtils.decode(geometry, GEOMETRY_PRECISION)
    val coordinates = DoubleArray(points.size * 2)
    points.forEachIndexed { index, point ->
      coordinates[index * 2] = point.latitude()
      coordinates[index * 2 + 1] = point.longitude()
    }
    nativeSetRoute(handle, coordinates, maneuversAlong(route), intersectionsAlong(route))
  }

  fun trafficControls(): List<TrafficControl> =
    if (handle == 0L) emptyList() else unpacked(nativeTrafficControls(handle))

  fun nextTrafficControl(): TrafficControl? =
    if (handle == 0L) null else unpacked(nativeNextTrafficControl(handle)).firstOrNull()

  fun addFix(location: Location) {
    if (handle == 0L) return
    val age = ((System.currentTimeMillis() - location.timestamp) / 1000.0).coerceIn(ACCEPTED_FIX_AGE)
    nativeAddFix(
      handle,
      location.latitude,
      location.longitude,
      (location.speed ?: 0.0).coerceAtLeast(0.0),
      location.bearing ?: Double.NaN,
      System.nanoTime() / NANOS_PER_SECOND - age
    )
  }

  fun startCamera(from: CameraState, density: Double) {
    if (handle == 0L) return
    nativeStartCamera(
      handle,
      doubleArrayOf(
        from.center.latitude(),
        from.center.longitude(),
        from.zoom,
        from.pitch,
        from.bearing,
        from.padding.top / density,
        from.padding.left / density,
        from.padding.bottom / density,
        from.padding.right / density
      )
    )
  }

  fun advance(viewport: GuidanceViewport, frameTimeNanos: Long, into: GuidanceFrame) {
    if (handle == 0L) return
    nativeAdvance(handle, viewport.values, frameTimeNanos / NANOS_PER_SECOND, into.values)
  }

  private fun maneuversAlong(route: NavigationRoute): DoubleArray {
    val packed = ArrayList<Double>()
    var travelled = 0.0
    for (leg in route.directionsRoute.legs().orEmpty()) {
      for (step in leg.steps().orEmpty()) {
        val maneuver = step.maneuver()
        if (maneuver.type() !in SILENT_MANEUVERS) {
          val location = maneuver.location()
          val after = maneuver.bearingAfter() ?: 0.0
          packed.add(location.latitude())
          packed.add(location.longitude())
          packed.add(travelled)
          packed.add(after - (maneuver.bearingBefore() ?: after))
          packed.add(if (maneuver.type() == "arrive") 1.0 else 0.0)
        }
        travelled += step.distance()
      }
    }
    return packed.toDoubleArray()
  }

  private fun intersectionsAlong(route: NavigationRoute): DoubleArray {
    val packed = ArrayList<Double>()
    var travelled = 0.0
    for (step in route.directionsRoute.legs().orEmpty().flatMap { it.steps().orEmpty() }) {
      for (intersection in step.intersections().orEmpty()) {
        val location = intersection.location()
        packed.add(location.latitude())
        packed.add(location.longitude())
        packed.add(travelled)
        packed.add(step.distance())
        packed.add(TrafficControlKind.codeAt(intersection).toDouble())
      }
      travelled += step.distance()
    }
    return packed.toDoubleArray()
  }

  private fun unpacked(packed: DoubleArray): List<TrafficControl> =
    packed.asList().chunked(TRAFFIC_CONTROL_STRIDE).mapNotNull { (latitude, longitude, distance, code) ->
      TrafficControlKind.of(code.toInt())?.let { TrafficControl(it, Point.fromLngLat(longitude, latitude), distance) }
    }

  companion object {
    private const val TRAFFIC_CONTROL_STRIDE = 4
    private const val GEOMETRY_PRECISION = 6
    private const val NANOS_PER_SECOND = 1e9
    private val ACCEPTED_FIX_AGE = -2.0..4.0
    private val SILENT_MANEUVERS = setOf("depart", "new name", "notification")

    init {
      System.loadLibrary("rnmbnguidance")
    }

    @JvmStatic private external fun nativeCreate(): Long
    @JvmStatic private external fun nativeDestroy(handle: Long)
    @JvmStatic private external fun nativeSetRoute(
      handle: Long,
      coordinates: DoubleArray,
      maneuvers: DoubleArray,
      intersections: DoubleArray
    )
    @JvmStatic private external fun nativeTrafficControls(handle: Long): DoubleArray
    @JvmStatic private external fun nativeNextTrafficControl(handle: Long): DoubleArray
    @JvmStatic private external fun nativeAddFix(
      handle: Long,
      latitude: Double,
      longitude: Double,
      speed: Double,
      heading: Double,
      timestamp: Double
    )
    @JvmStatic private external fun nativeStartCamera(handle: Long, camera: DoubleArray)
    @JvmStatic private external fun nativeAdvance(
      handle: Long,
      viewport: DoubleArray,
      now: Double,
      output: DoubleArray
    )
  }
}
