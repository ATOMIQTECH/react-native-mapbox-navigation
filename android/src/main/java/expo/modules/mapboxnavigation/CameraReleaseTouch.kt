package expo.modules.mapboxnavigation

import android.annotation.SuppressLint
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs

internal class CameraReleaseTouch(
  map: View,
  private val onRelease: () -> Unit
) : View.OnTouchListener, View.OnGenericMotionListener {
  private val slop = DRAG_DP * map.resources.displayMetrics.density
  private val doubleTap = GestureDetector(
    map.context,
    object : GestureDetector.SimpleOnGestureListener() {
      override fun onDoubleTap(event: MotionEvent): Boolean {
        onRelease()
        return false
      }
    }
  ).apply { setIsLongpressEnabled(false) }
  private var startX = 0f
  private var startY = 0f

  init {
    map.setOnTouchListener(this)
    map.setOnGenericMotionListener(this)
  }

  @SuppressLint("ClickableViewAccessibility")
  override fun onTouch(view: View, event: MotionEvent): Boolean {
    doubleTap.onTouchEvent(event)
    when (event.actionMasked) {
      MotionEvent.ACTION_DOWN -> {
        startX = event.x
        startY = event.y
      }
      MotionEvent.ACTION_POINTER_DOWN -> onRelease()
      MotionEvent.ACTION_MOVE -> if (abs(event.x - startX) + abs(event.y - startY) > slop) onRelease()
    }
    return false
  }

  override fun onGenericMotion(view: View, event: MotionEvent): Boolean {
    if (event.actionMasked == MotionEvent.ACTION_SCROLL) onRelease()
    return false
  }

  private companion object {
    const val DRAG_DP = 8f
  }
}
