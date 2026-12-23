import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtWebChannel
import QtWebEngine

import qmlcomponents
import "qrc:/qt/qml/qmlcomponents/qml/"
import QtQuick.LegacyControls

Item {
  id: root
  implicitWidth: 601
  implicitHeight: 35

  required property var taskRewardCounts
  property var progressNorm: 0.0
  property int claimedRewards: 0

  readonly property int progressbarTipAlignMargin: 7

  TibiaProgressBar {
    id: splittedBar

    anchors.top: parent.top
    anchors.topMargin: root.progressbarTipAlignMargin
    anchors.left: parent.left
    anchors.right: progressbarTip.left
    height: TibiaStyle.progressBarLargeHeight

    fillPercentage: progressNorm

    frameSource: "/images/1pixel-down-frame.png"
    backgroundSource: "/images/progressbar-grey-18px.png"
    fillSource: "/images/progressbar-green-large.png"

    frameBorder {
      left: 1
      right: 1
      top: 1
      bottom: 1
    } //frameBorder

    fillOffset {
      left: 1
      right: 1
      top: 1
      bottom: 1
    } //fillOffset

    Repeater {
      model: root.taskRewardCounts.length

      Item {
        TibiaVerticalSeparator {
          id: separator
          x: (splittedBar.width/root.taskRewardCounts[root.taskRewardCounts.length -1]) *   root.taskRewardCounts[index]
          y: 1
          z: 999
          height: 19
          visible: index != 0 && index != root.taskRewardCounts.length -1
        } // VerticalSeparator

        TibiaText {
          text: root.taskRewardCounts[index]

          anchors.horizontalCenter: separator.horizontalCenter
          anchors.top: separator.top
          anchors.topMargin: splittedBar.height
        } // TibiaText
      } // Item
    } // Repeater
  } // TibiaProgressBar

  Image {
    id: progressbarTip
    anchors.top: parent.top
    anchors.right: parent.right

    property bool completelyFilled: claimedRewards >= taskRewardCounts[taskRewardCounts.length - 1]
    //anchors.left: splittedBar.right
    //anchors.verticalCenter: splittedBar.verticalCenter
    source: completelyFilled ? "/images/skin/classic/progressbar-tip-green.png" : "/images/skin/classic/progressbar-tip-grey.png"

    TibiaText {
      anchors.verticalCenter: parent.verticalCenter
      anchors.left: parent.left
      anchors.leftMargin: claimedRewards < 10 ? TibiaStyle.marginRelated * 4 + TibiaStyle.marginNarrow : TibiaStyle.marginRelated * 3 + TibiaStyle.marginNarrow
      text: claimedRewards
    } //TibiaText
  } //Image
} // Item
