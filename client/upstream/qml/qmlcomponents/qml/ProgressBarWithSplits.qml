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
  implicitWidth: 500
  implicitHeight: 35

  required property var taskRewardCounts

  property var progressNorm: 0.0

  property int progressBarSpacing: 32

  property int claimedRewards: 0

  RowLayout {
    
    anchors.fill: parent

    ColumnLayout {
      Layout.topMargin: 0
      Layout.fillWidth: true


      TibiaProgressBar {

        id: splittedBar
        Layout.topMargin: 0
        Layout.leftMargin: progressBarSpacing
        Layout.rightMargin: progressBarSpacing
        Layout.fillWidth: true
        Layout.preferredHeight: 20
        z: 1

        fillPercentage: progressNorm

        frameSource: "/images/1pixel-down-frame.png"
        backgroundSource: "/images/progressbar-grey-18px.png"
        fillSource: "/images/progressbar-green-large.png"

        frameBorder {
          left: 1
          right: 1
          top: 1
          bottom: 1
        }

        fillOffset {
          left: 1
          right: 1
          top: 1
          bottom: 1
        }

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
                anchors.topMargin: 20
          
                visible: true
            
            } // TibiaText

          } // Item

        } // Repeater

        Image {
          property bool completelyFilled: claimedRewards >= taskRewardCounts[taskRewardCounts.length - 1]
          anchors.left: splittedBar.right
          anchors.verticalCenter: splittedBar.verticalCenter
          source: completelyFilled ? "/images/skin/classic/progressbar-tip-green.png" : "/images/skin/classic/progressbar-tip-grey.png"

          TibiaText {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: claimedRewards < 10 ? TibiaStyle.marginRelated * 4 + TibiaStyle.marginNarrow : TibiaStyle.marginRelated * 3 + TibiaStyle.marginNarrow
            text: claimedRewards
          }

        }

      } // TibiaProgressBar


      Item {
        Layout.fillHeight: true
      } // Item
    }
    
    
  } // RowLayout

} // Item
