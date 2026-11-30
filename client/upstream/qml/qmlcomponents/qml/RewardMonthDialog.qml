import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import qmlcomponents

TibiaDialog {
  id: rewardMonthDialog
  caption: qsTrId("rewardmonth_dialog_caption")
  width: 934

  property var imbuementIconSize: 66

  property var controller: null
  
  property bool showHint: controller != null? controller.showHint : 0
  property int collectedRewards: controller != null? controller.collectedRewards : 0
  readonly property int _COLLECTED_REWARDS_NEEDED_FOR_BONUS_REWARD: 30
  property string experience: controller != null? controller.experience : 0
  property var rewardDayList: controller != null? controller.rewardDayList: null

  initialFocusItem: rewardMonthDialog
  KeyNavigation.tab: rewardMonthDialog

  onCancelPressedFunction: function() { closeButton.clicked(); }

  ColumnLayout {
    id: dialogColumnLayout
    
    anchors {
      left: parent.left
      top: parent.top
      right: parent.right
    }
    spacing: TibiaStyle.marginUnrelated

    RowLayout {

      spacing: TibiaStyle.marginNarrow
      TibiaText {
        text: qsTrId("rewardmonth_claim_reward_text")
      }

      TibiaGuiHelp {
        text: qsTrId("rewardmonth_hint_text")
        Layout.alignment: Qt.AlignTop
        Layout.leftMargin: TibiaStyle.marginRelated
        visible: showHint
      }

    } // RowLayout

    Item {
      Layout.fillWidth: true
      Layout.preferredHeight: TibiaStyle.marginRelated 
    } // Item

    RowLayout {

      spacing: TibiaStyle.marginUnrelated

      TibiaText {
        Layout.alignment: Qt.AlignTop
        text: qsTrId("rewardmonth_progress")
      }
       

      ProgressBarWithSplits {
        Layout.preferredWidth: 601
        Layout.alignment: Qt.AlignTop
        Layout.leftMargin: - 30
        taskRewardCounts: [ 0, 5, 10, 15, 20, 25, 30 ]
        progressNorm: Math.min(collectedRewards / _COLLECTED_REWARDS_NEEDED_FOR_BONUS_REWARD, 1.0)
        claimedRewards: collectedRewards

      }

      Item {
        Layout.fillWidth: true
      }
      
      RowLayout {
        spacing: TibiaStyle.marginNarrow
        Layout.alignment: Qt.AlignTop | Qt.AlignRight

        TibiaCurrencyView {
          Layout.preferredWidth: TibiaStyle.currencyViewWidthLong
          balance: experience
          rightAligned: true
 
        } //TibiaCurrencyView

        Image {
          source: "/images/rewardmonth/icon-reward-xp.png"
        } //Image

      } // RowLayout

    
    } // RowLayout


    TibiaFrame1PixelDown {
      //anchors.fill: parent
      //anchors.margins: TibiaStyle.dialogContentToFrameMargin
      Layout.preferredHeight: 400
      Layout.preferredWidth: 901
    
      BorderImage {
        smooth: false
        anchors.fill: parent
        anchors.margins: 1
        source: "/images/background-dark.png"
        horizontalTileMode: BorderImage.Repeat
        verticalTileMode: BorderImage.Repeat
        visible: true
        cache: false
    
        TibiaScrollView {
          id: containerScrollView
          
          anchors.fill: parent
          anchors.leftMargin: 1
          anchors.topMargin:1
          anchors.rightMargin: 4
        
          GridView {
            id: rewardGrid
            model: rewardDayList
            topMargin: 4 //TibiaStyle.marginRelated
            leftMargin: -2//TibiaStyle.marginRelated
            rightMargin: 10
            bottomMargin: 0
            anchors.centerIn: parent
            preferredHighlightBegin: 4
            snapMode: GridView.SnapToRow
        
            boundsBehavior: Flickable.StopAtBounds
            interactive: false //prevent flick behavior on touch screens
            footer: Item {
              height: TibiaStyle.marginNarrow
              width: TibiaStyle.marginNarrow * 2
            }
            
            cellHeight: 177 + TibiaStyle.marginRelated//187 + TibiaStyle.marginRelated
            cellWidth: 286 + TibiaStyle.marginRelated

            function scrollToCurrentDay() {
              if (model) {
                let dayIndex = 0;

                var _helperModel = AbstractItemModelHelper.wrapInHelperProxyModel(rewardDayList);
                var count = 0;
                for (var i = 0; i < _helperModel.rowCount(); i++) {
                  var tempModelData = _helperModel.sourceItemDataByRowIndex(i);
                  if (tempModelData.isCurrentDay) {
                    dayIndex = i;
                  }
                }
                if (dayIndex >= 0) {
                  positionViewAtIndex(dayIndex, GridView.Contain);
                }
              }
            }
            
            Component.onCompleted: scrollToCurrentDay()
            onModelChanged: scrollToCurrentDay()

            delegate: TibiaFrame2PixelUpFilledWithCaption {
              
              id: offerFrame
              required property int index
              required property var modelData
              property bool showBorder: modelData.isCurrentDay || modelData.claimType == TibiaEnums.AlreadyClaimed || modelData.claimType == TibiaEnums.NotClaimedNotClaimable 
              property color borderColor: {
                if (modelData.isCurrentDay) {
                  return "yellow";
                } else if (modelData.claimType == TibiaEnums.AlreadyClaimed) {
                  return "green";
                } else if (modelData.claimType == TibiaEnums.NotClaimedNotClaimable) {
                  return "red";
                } else {
                  return "transparent";
                }
              }
              property bool showAvailability: modelData.claimEndTimestamp !== null
              property string availabilityCaption: {
                if (showAvailability) {
                  if (modelData.claimType == TibiaEnums.Claimable) {
                    return qsTrId("rewardmonth_available_until_caption");
                  } else if (modelData.claimType == TibiaEnums.ClaimableInFuture) {
                    return qsTrId("rewardmonth_available_in_caption");
                  }
                }
                return null;
              }
              property string claimCountdownColor: {
                if (showAvailability) {
                  if (modelData.claimType == TibiaEnums.Claimable && !modelData.isCurrentDay) {
                    return TibiaStyle.red2;
                  } else if (modelData.claimType == TibiaEnums.Claimable) {
                    return TibiaStyle.green1;
                  } else if (modelData.claimType == TibiaEnums.ClaimableInFuture) {
                    return TibiaStyle.white3;
                  }
                }
                return TibiaStyle.white3;
              }

              property int secondsLeft: 0

              Component.onCompleted: calculateSecondsLeft()

              function calculateSecondsLeft() {
                if (modelData.claimEndTimestamp !== null) {
                  secondsLeft = (modelData.claimEndTimestamp - Date.now()) / 1000;
                } else {
                  secondsLeft = 0;
                }
              }

              Loader {
                id: timerLoader
                Component {
                  id: timerComponent
                  Timer {
                    interval: 1000
                    onTriggered: calculateSecondsLeft()
                    running: true
                    repeat: true
                  }
                }
                sourceComponent: showAvailability ? timerComponent : undefined
              }

              width: 286
              height: 177//187
              caption: modelData.caption

              TibiaGuiHelp {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.rightMargin: TibiaStyle.marginRelated
                anchors.topMargin: TibiaStyle.marginNarrow +1
                text: modelData.rewardTooltip
                useRichText: true
                visible: modelData.isElided
              }
              
              Rectangle {
               anchors.fill: parent
               anchors.margins: -1
               color: "transparent"
               border { color: borderColor; width: 1 }
               visible: borderColor != "transparent"
             } // Rectangle

              TibiaFrame1PixelDown {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.left: parent.left
                anchors.topMargin: offerFrame.captionHeight + TibiaStyle.marginRelated
                anchors.leftMargin: TibiaStyle.marginRelated
                anchors.rightMargin: TibiaStyle.marginRelated
                height: 124//134

                
                TibiaDisabledOverlay {
                  anchors.fill: parent
                  anchors.margins: 1
                  visible: modelData.claimType == TibiaEnums.ERewardMonthClaimType.NotClaimedNotClaimable
                  z: 99
                } //TibiaDisabledOverlay 

                BorderImage {
                  smooth: false
                  anchors.fill: parent
                  anchors.margins: 1
                  source: "/images/background-dark.png"
                  horizontalTileMode: BorderImage.Repeat
                  verticalTileMode: BorderImage.Repeat
                  visible: true
                  cache: false

                  Item  {
                    id: contentItem
                    anchors.fill: parent
                 
                 
                    TibiaText {
                     id: objectInformation
                     anchors.fill: parent
                     height: 120//130

                     text: modelData.rewardInformation
                     wrapMode: TextEdit.Wrap
                     textFormat: TextEdit.RichText
                     clip: true
                   } //TibiaText
                  
                  } // Item

                } // BorderImage

              } // TibiaFrame1PixelDown

              RowLayout {

                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.rightMargin: TibiaStyle.marginRelated
                anchors.bottomMargin: TibiaStyle.marginRelated
                spacing: TibiaStyle.marginRelated

                TibiaText {
                  id: availabilityText
                  text: availabilityCaption
                  visible: availabilityText !== null
                
                } // 
                
                TibiaFrame1PixelDown {
                  id: timerFrame
                  
                  Layout.preferredHeight: 17
                  Layout.preferredWidth: TibiaStyle.buttonWidthWide
                
                  visible: showAvailability
                  //anchors.right: claimButton.left        
                
                  z: -1
                  BorderImage {
                    smooth: false
                    anchors.fill: parent
                    anchors.margins: 1
                    source: "/images/backdrop-dark-grey.png"
                    horizontalTileMode: BorderImage.Repeat
                    verticalTileMode: BorderImage.Repeat
                    visible: true
                    // cache is set to false because of a strange error (TIBIA-17267)
                    // when used in a grid view delegate and scrolling down sometimes the backgroung graphics seem to
                    // be drawn over the currencyIconImage. setting cache to false prevents this
                    cache: false
                  } //Image

                  TibiaText {
                    text: `${TextHelper.formatSecondsToCompactHoursMinutesTimeString(secondsLeft)}`
                    anchors.centerIn: parent
                    visible: timerFrame.visible
                    color: claimCountdownColor
                  } // TibiaText
                } //TibiaFrame1PixelDown
                
                
                TibiaButton {
                  id: claimButton
                  property int dayIndex: index

                  text: (modelData.claimType == TibiaEnums.ERewardMonthClaimType.NotClaimedNotClaimable) ? qsTrId("rewardmonth_singlereward_missed") : (modelData.claimType == TibiaEnums.ERewardMonthClaimType.AlreadyClaimed ? qsTrId("rewardmonth_singlereward_claimed") : qsTrId("rewardmonth_singlereward_claim"))
               
                  Layout.preferredWidth: 74
                
                  enabled: modelData.claimType == TibiaEnums.ERewardMonthClaimType.Claimable
                  checkable: modelData.claimType == TibiaEnums.ERewardMonthClaimType.Claimable
                  buttonShouldBeChecked:  (modelData.claimType == TibiaEnums.ERewardMonthClaimType.AlreadyClaimed || modelData.claimType == TibiaEnums.ERewardMonthClaimType.NotClaimedNotClaimable)
                  useButtonShouldBeChecked: true
                  color: "grey"
                  tooltipText: modelData.claimType == TibiaEnums.ERewardMonthClaimType.ClaimableInFuture ? qsTrId("rewardmonth_singlereward_claimable_future_tooltip") : ""
                  tooltipTextChecked: ""
                  imageSource: (modelData.claimType == TibiaEnums.ERewardMonthClaimType.AlreadyClaimed) ? "qrc:/images/icon-yes.png" : (modelData.claimType == TibiaEnums.ERewardMonthClaimType.NotClaimedNotClaimable ? "qrc:/images/icon-no.png" : "")
                  imageAnchor: "left"
                  imageXOffset: 2
                  textXOffset: (enabled || modelData.claimType == TibiaEnums.ERewardMonthClaimType.ClaimableInFuture) ? 0 : 13
                
                  onClicked: {
                    if (controller != null) {
                      controller.claimReward(dayIndex);
                    }
                  } //onClicked
                } // TibiaButton

              } // RowLayout
            
        
            } // TibiaFrame2PixelUpFilled (delegate)
            
          } // GridView
        }  //TibiaScrollView
      } // BorderImage
    } // TibiaFrame1PixelDown

    TibiaHorizontalSeparator {
      Layout.fillWidth: true
    }
    
    RowLayout {
      Layout.fillWidth: true
      spacing: TibiaStyle.marginRelated


      Item {
        Layout.fillWidth: true
        height: 1
      }

      TibiaButton {
        id: closeButton
        Layout.alignment: Qt.AlignRight
        text: qsTrId("close")
        onClicked: controller.requestClose();
      } // TibiaButton

    }

  } // ColumnLayout
} // TibiaDialog
