---@meta
-- Brute LuaLS (lua-language-server) type definitions.
-- Point `workspace.library` in `.luarc.json` at this directory for autocomplete,
-- hover documentation, and static type checking of Brute UI scripts.

---@alias BruteColor string|integer
---@alias BruteEasing "linear"|"easeInQuad"|"easeOutQuad"|"easeInOutQuad"|"easeOutCubic"|"easeInOutCubic"
---@alias BruteAnimatedProperty "opacity"|"offsetX"|"offsetY"|"width"|"ratio"|"backgroundColor"|"color"|"borderColor"
---@alias BruteMainAxisAlignment "start"|"center"|"end"|"spaceBetween"|"spaceAround"
---@alias BruteTextAlignment "start"|"center"|"end"
---@alias BruteTextOverflow "clip"|"ellipsis"
---@alias BruteImageFit "contain"|"cover"|"stretch"
---@alias BrutePositionMode "flow"|"absolute"

---@class BruteGradient
---@field angle? number Angle in degrees (default 150 for Panel, 160 for Popup, 0 for ProgressBar).
---@field startColor BruteColor
---@field endColor BruteColor

---@class BruteAnimationOptions
---@field delay? number Delay in seconds before starting (default 0).
---@field loop? boolean Repeat animation continuously (default false).
---@field pingPong? boolean Alternate forward and reverse playback (default false).

---@class BruteTimelineBlock
---@field x number Horizontal position before zoom scaling.
---@field width number Block width before zoom scaling.
---@field color? BruteColor Fill color.
---@field appName? string Application or label name.
---@field duration? string Formatted duration string.
---@field timeRange? string Formatted time range string.

---@class BruteTimelineMarker
---@field x number Horizontal position before zoom scaling.
---@field label? string Axis label text.

---@class BruteWidgetBase
---@field id? string Unique widget identifier for `ui.*` lookups.
---@field width? integer Explicit width in pixels.
---@field height? integer Explicit height in pixels.
---@field minWidth? integer Minimum width in pixels.
---@field minHeight? integer Minimum height in pixels.
---@field maxWidth? integer Maximum width in pixels.
---@field maxHeight? integer Maximum height in pixels.
---@field horizontalStretch? number Relative horizontal stretch factor in HorizontalBox.
---@field verticalStretch? number Relative vertical stretch factor in VerticalBox.
---@field visible? boolean Visibility flag (default true).
---@field position? BrutePositionMode Flow or absolute positioning (default "flow").
---@field x? integer X offset relative to parent when position is "absolute".
---@field y? integer Y offset relative to parent when position is "absolute".
---@field zIndex? integer Stacking order for paint and reverse hit-testing (default 0).
---@field tooltip? string Hover tooltip text.
---@field opacity? number Opacity in [0.0, 1.0] (default 1.0).
---@field offsetX? number Visual horizontal translation offset in pixels.
---@field offsetY? number Visual vertical translation offset in pixels.
---@field clip? boolean Clip child painting to this widget's visual bounds.
---@field children? BruteWidgetNode[] Array of child widget tables.

---@class BruteWindowNode : BruteWidgetBase
---@field type "Window"
---@field backgroundColor? BruteColor
---@field padding? integer

---@class BrutePanelNode : BruteWidgetBase
---@field type "Panel"
---@field backgroundColor? BruteColor
---@field linearGradient? BruteGradient
---@field borderRadius? number
---@field borderWidth? number
---@field borderColor? BruteColor
---@field padding? integer
---@field paddingLeft? integer
---@field paddingTop? integer
---@field paddingRight? integer
---@field paddingBottom? integer

---@class BruteScrollContainerNode : BruteWidgetBase
---@field type "ScrollContainer"
---@field backgroundColor? BruteColor
---@field scrollStep? number Pixels scrolled per wheel notch (default 48).

---@class BruteVerticalBoxNode : BruteWidgetBase
---@field type "VerticalBox"
---@field backgroundColor? BruteColor
---@field spacing? integer
---@field alignment? BruteMainAxisAlignment
---@field padding? integer
---@field paddingLeft? integer
---@field paddingTop? integer
---@field paddingRight? integer
---@field paddingBottom? integer

---@class BruteHorizontalBoxNode : BruteWidgetBase
---@field type "HorizontalBox"
---@field backgroundColor? BruteColor
---@field spacing? integer
---@field alignment? BruteMainAxisAlignment
---@field padding? integer
---@field paddingLeft? integer
---@field paddingTop? integer
---@field paddingRight? integer
---@field paddingBottom? integer

---@class BruteTextNode : BruteWidgetBase
---@field type "Text"
---@field text? string
---@field fontSize? integer
---@field fontWeight? integer Font weight (e.g. 400, 600, 700, 800).
---@field letterSpacing? number Additional character spacing in pixels.
---@field wrap? boolean Enable word wrapping.
---@field overflow? BruteTextOverflow Clip or ellipsis truncation.
---@field horizontalAlignment? BruteTextAlignment
---@field verticalAlignment? BruteTextAlignment
---@field color? BruteColor

---@class BruteButtonNode : BruteWidgetBase
---@field type "Button"
---@field label? string
---@field fontSize? integer
---@field fontWeight? integer
---@field paddingX? integer
---@field paddingY? integer
---@field normalColor? BruteColor
---@field hoverColor? BruteColor
---@field pressedColor? BruteColor
---@field textColor? BruteColor
---@field borderRadius? number
---@field borderWidth? number
---@field borderColor? BruteColor
---@field onClick? fun()

---@class BruteImageNode : BruteWidgetBase
---@field type "Image"
---@field source? string Path to a raster (.png, etc.) or vector (.svg) image file.
---@field fit? BruteImageFit

---@class BruteListNode : BruteWidgetBase
---@field type "List"
---@field items? string[]
---@field itemHeight? integer
---@field fontSize? integer
---@field selectedIndex? integer 1-based initially selected row index.
---@field backgroundColor? BruteColor
---@field rowColorEven? BruteColor
---@field rowColorOdd? BruteColor
---@field rowHoverColor? BruteColor
---@field rowSelectedColor? BruteColor
---@field textColor? BruteColor
---@field onSelect? fun(index: integer, item: string)

---@class BruteTextInputNode : BruteWidgetBase
---@field type "TextInput"
---@field text? string
---@field placeholder? string
---@field fontSize? integer
---@field fontWeight? integer
---@field textColor? BruteColor
---@field backgroundColor? BruteColor
---@field borderColor? BruteColor
---@field focusBorderColor? BruteColor
---@field borderWidth? number
---@field borderRadius? number
---@field paddingX? integer
---@field paddingY? integer
---@field onEdited? fun(text: string)
---@field onAccepted? fun(text: string)

---@class BruteTextAreaNode : BruteWidgetBase
---@field type "TextArea"
---@field text? string
---@field placeholder? string
---@field fontSize? integer
---@field fontWeight? integer
---@field textColor? BruteColor
---@field backgroundColor? BruteColor
---@field borderColor? BruteColor
---@field borderWidth? number
---@field borderRadius? number
---@field paddingX? integer
---@field paddingY? integer
---@field onEdited? fun(text: string)

---@class BruteToggleSwitchNode : BruteWidgetBase
---@field type "ToggleSwitch"
---@field checked? boolean
---@field offColor? BruteColor
---@field onColor? BruteColor
---@field thumbColor? BruteColor
---@field onChanged? fun(checked: boolean)

---@class BruteSliderNode : BruteWidgetBase
---@field type "Slider"
---@field min? number
---@field max? number
---@field step? number
---@field value? number
---@field trackColor? BruteColor
---@field fillColor? BruteColor
---@field thumbColor? BruteColor
---@field onChanged? fun(value: number)

---@class BruteResizeHandleNode : BruteWidgetBase
---@field type "ResizeHandle"
---@field barColor? BruteColor
---@field hoverColor? BruteColor
---@field onDragMoved? fun(deltaY: integer) Incremental vertical drag delta in pixels.
---@field onDragFinished? fun()
---@field onDoubleClicked? fun()

---@class BrutePopupNode : BruteWidgetBase
---@field type "Popup"
---@field backgroundColor? BruteColor
---@field linearGradient? BruteGradient
---@field borderRadius? number
---@field borderWidth? number
---@field borderColor? BruteColor
---@field padding? integer
---@field dismissOnOutsideClick? boolean
---@field onDismiss? fun()

---@class BruteProgressBarNode : BruteWidgetBase
---@field type "ProgressBar"
---@field ratio? number Progress fill ratio in [0.0, 1.0].
---@field borderRadius? number
---@field trackColor? BruteColor
---@field fillColor? BruteColor
---@field fillGradient? BruteGradient

---@class BruteTimelineCanvasNode : BruteWidgetBase
---@field type "TimelineCanvas"
---@field zoomFactor? number Horizontal scale factor (default 1.0).
---@field borderRadius? number
---@field borderWidth? number
---@field borderColor? BruteColor
---@field backgroundColor? BruteColor
---@field markerColor? BruteColor
---@field blocks? BruteTimelineBlock[]
---@field markers? BruteTimelineMarker[]
---@field onBlockHover? fun(block: BruteTimelineBlock|nil)

---@alias BruteWidgetNode
---| BruteWindowNode
---| BrutePanelNode
---| BruteScrollContainerNode
---| BruteVerticalBoxNode
---| BruteHorizontalBoxNode
---| BruteTextNode
---| BruteButtonNode
---| BruteImageNode
---| BruteListNode
---| BruteTextInputNode
---| BruteTextAreaNode
---| BruteToggleSwitchNode
---| BruteSliderNode
---| BruteResizeHandleNode
---| BrutePopupNode
---| BruteProgressBarNode
---| BruteTimelineCanvasNode

---@class BruteWidgetHandle
local BruteWidgetHandle = {}

---@return string
function BruteWidgetHandle:getId() end

---@param text string
---@return boolean
function BruteWidgetHandle:setText(text) end

---@return string|nil
function BruteWidgetHandle:getText() end

---@param label string
---@return boolean
function BruteWidgetHandle:setLabel(label) end

---@param color BruteColor
---@return boolean
function BruteWidgetHandle:setColor(color) end

---@param color BruteColor
---@return boolean
function BruteWidgetHandle:setBackgroundColor(color) end

---@param visible boolean
---@return boolean
function BruteWidgetHandle:setVisible(visible) end

---@param opacity number
---@return boolean
function BruteWidgetHandle:setOpacity(opacity) end

---@param offsetX number
---@param offsetY number
---@return boolean
function BruteWidgetHandle:setOffset(offsetX, offsetY) end

---@param property BruteAnimatedProperty
---@param from number|BruteColor
---@param to number|BruteColor
---@param durationSeconds number
---@param easing? BruteEasing
---@param options? BruteAnimationOptions
---@return boolean
function BruteWidgetHandle:animate(property, from, to, durationSeconds, easing, options) end

---@param sourcePath string
---@return boolean
function BruteWidgetHandle:setImageSource(sourcePath) end

---@param items string[]
---@return boolean
function BruteWidgetHandle:setItems(items) end

---@param item string
---@return boolean
function BruteWidgetHandle:appendItem(item) end

---@return boolean
function BruteWidgetHandle:clearItems() end

---@param index integer 1-based row index (<= 0 clears selection).
---@return boolean
function BruteWidgetHandle:setSelectedIndex(index) end

---@return integer|nil 1-based selected row index.
function BruteWidgetHandle:getSelectedIndex() end

---@param width integer
---@return boolean
function BruteWidgetHandle:setWidth(width) end

---@param height integer
---@return boolean
function BruteWidgetHandle:setHeight(height) end

---@param checked boolean
---@return boolean
function BruteWidgetHandle:setChecked(checked) end

---@return boolean|nil
function BruteWidgetHandle:getChecked() end

---@param value number
---@return boolean
function BruteWidgetHandle:setValue(value) end

---@return number|nil
function BruteWidgetHandle:getValue() end

---@param ratio number Value in [0.0, 1.0].
---@return boolean
function BruteWidgetHandle:setRatio(ratio) end

---@param blocks BruteTimelineBlock[]
---@return boolean
function BruteWidgetHandle:setBlocks(blocks) end

---@param markers BruteTimelineMarker[]
---@return boolean
function BruteWidgetHandle:setMarkers(markers) end

---@param zoomFactor number
---@return boolean
function BruteWidgetHandle:setZoomFactor(zoomFactor) end

---@return boolean
function BruteWidgetHandle:openPopup() end

---@return boolean
function BruteWidgetHandle:closePopup() end

---@class BruteUi
ui = {}

---Updates text on a Text, TextInput, or TextArea widget.
---@param id string
---@param text string
---@return boolean
function ui.setText(id, text) end

---Reads text from a Text, TextInput, TextArea, or Button widget.
---@param id string
---@return string|nil
function ui.getText(id) end

---Updates a Button widget's label text.
---@param id string
---@param label string
---@return boolean
function ui.setLabel(id, label) end

---Updates foreground/text color on a Text or Button widget.
---@param id string
---@param color BruteColor
---@return boolean
function ui.setColor(id, color) end

---Updates background color on a container or input widget.
---@param id string
---@param color BruteColor
---@return boolean
function ui.setBackgroundColor(id, color) end

---Shows or hides any widget by ID.
---@param id string
---@param visible boolean
---@return boolean
function ui.setVisible(id, visible) end

---Sets widget opacity in [0.0, 1.0] (paint-only).
---@param id string
---@param opacity number
---@return boolean
function ui.setOpacity(id, opacity) end

---Sets visual translation offset in pixels (paint-only).
---@param id string
---@param offsetX number
---@param offsetY number
---@return boolean
function ui.setOffset(id, offsetX, offsetY) end

---Starts a time-based property animation on a widget.
---@param id string
---@param property BruteAnimatedProperty
---@param from number|BruteColor
---@param to number|BruteColor
---@param durationSeconds number
---@param easing? BruteEasing
---@param options? BruteAnimationOptions
---@return boolean
function ui.animate(id, property, from, to, durationSeconds, easing, options) end

---Schedules a one-shot callback after delaySeconds.
---@param delaySeconds number
---@param fn fun()
---@return integer|nil timerId
function ui.setTimeout(delaySeconds, fn) end

---Schedules a repeating callback every intervalSeconds.
---@param intervalSeconds number
---@param fn fun()
---@return integer|nil timerId
function ui.setInterval(intervalSeconds, fn) end

---Cancels a scheduled timer by ID.
---@param timerId integer
---@return boolean
function ui.cancelTimer(timerId) end

---Updates an Image widget's raster or SVG file path.
---@param id string
---@param sourcePath string
---@return boolean
function ui.setImageSource(id, sourcePath) end

---Replaces all items in a List widget.
---@param id string
---@param items string[]
---@return boolean
function ui.setItems(id, items) end

---Appends a single item string to a List widget.
---@param id string
---@param item string
---@return boolean
function ui.appendItem(id, item) end

---Removes all items from a List widget.
---@param id string
---@return boolean
function ui.clearItems(id) end

---Sets the selected row in a List widget (1-based; <= 0 clears).
---@param id string
---@param index integer
---@return boolean
function ui.setSelectedIndex(id, index) end

---Returns the selected row index in a List widget (1-based).
---@param id string
---@return integer|nil
function ui.getSelectedIndex(id) end

---Sets explicit width on a widget in pixels (layout-dirty).
---@param id string
---@param width integer
---@return boolean
function ui.setWidth(id, width) end

---Sets explicit height on a widget in pixels (layout-dirty).
---@param id string
---@param height integer
---@return boolean
function ui.setHeight(id, height) end

---Sets checked state on a ToggleSwitch.
---@param id string
---@param checked boolean
---@return boolean
function ui.setChecked(id, checked) end

---Gets checked state from a ToggleSwitch.
---@param id string
---@return boolean|nil
function ui.getChecked(id) end

---Sets current value on a Slider.
---@param id string
---@param value number
---@return boolean
function ui.setValue(id, value) end

---Gets current value from a Slider.
---@param id string
---@return number|nil
function ui.getValue(id) end

---Sets fill ratio on a ProgressBar in [0.0, 1.0] (paint-only).
---@param id string
---@param ratio number
---@return boolean
function ui.setRatio(id, ratio) end

---Replaces TimelineCanvas blocks (paint-only).
---@param id string
---@param blocks BruteTimelineBlock[]
---@return boolean
function ui.setBlocks(id, blocks) end

---Replaces TimelineCanvas markers (paint-only).
---@param id string
---@param markers BruteTimelineMarker[]
---@return boolean
function ui.setMarkers(id, markers) end

---Sets TimelineCanvas horizontal zoom factor (paint-only).
---@param id string
---@param zoomFactor number
---@return boolean
function ui.setZoomFactor(id, zoomFactor) end

---Opens a Popup widget.
---@param id string
---@return boolean
function ui.openPopup(id) end

---Closes a Popup widget.
---@param id string
---@return boolean
function ui.closePopup(id) end

---Looks up a widget by ID and returns a safe handle.
---@param id string
---@return BruteWidgetHandle|nil
function ui.getWidget(id) end

---Packs an opaque RGB color (0-255 per channel).
---@param r integer
---@param g integer
---@param b integer
---@return integer
function ui.rgb(r, g, b) end

---Packs a straight-alpha RGBA color (0-255 per channel).
---@param r integer
---@param g integer
---@param b integer
---@param a integer
---@return integer
function ui.rgba(r, g, b, a) end

---Prints a diagnostic message to stdout.
---@param message string
function ui.log(message) end
