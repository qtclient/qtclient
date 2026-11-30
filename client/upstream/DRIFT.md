# CIP drift

## Protocol version

- protocol: ClientVersion/CLIENT_VERSION already 1540 (15.40)

From `15.33` (5acf1caf04e0) to `15.40` (c91050954cc2).

## QML files

**Added (2)**

- `qmlcomponents/qml/ProgressBarWithSplits.qml`
- `qmlcomponents/qml/RewardMonthDialog.qml`

**Changed (34)**

- `QtQuick/LegacyControls/BasicTableView.qml`
- `QtQuick/LegacyControls/TableViewOld.qml`
- `QtQuick/LegacyControls/qmldir`
- `qmlcomponents/qml/CalendarDialog.qml`
- `qmlcomponents/qml/CharacterInfoDialog.qml`
- `qmlcomponents/qml/EditMinimapMarkerDialog.qml`
- `qmlcomponents/qml/GemAtelierGemReshapeDialog.qml`
- `qmlcomponents/qml/ItemInfoDialog.qml`
- `qmlcomponents/qml/MarketCategorySelection.qml`
- `qmlcomponents/qml/RewardWallDialog.qml`
- `qmlcomponents/qml/StashDialog.qml`
- `qmlcomponents/qml/TibiaButton.qml`
- `qmlcomponents/qml/TibiaCalendarDay.qml`
- `qmlcomponents/qml/TibiaComboBox.qml`
- `qmlcomponents/qml/TibiaCurrencyView.qml`
- `qmlcomponents/qml/TibiaProgressBar.qml`
- `qmlcomponents/qml/TibiaProgressBarDoubleBars.qml`
- `qmlcomponents/qml/TooltipBase.qml`
- `qmlcomponents/qml/battlelist.qml`
- `qmlcomponents/qml/charactertrade/CharacterTradeHighlightPicker.qml`
- `qmlcomponents/qml/charactertrade/CharacterTradeItemPicker.qml`
- `qmlcomponents/qml/charactertrade/CharacterTradeNotifications.qml`
- `qmlcomponents/qml/gamewindow.qml`
- `qmlcomponents/qml/prey/SinglePreyView.qml`
- `qmlcomponents/qml/qmldir`
- `qmlcomponents/qml/taskboard/BountyTaskDialogTab.qml`
- `qmlcomponents/qml/taskboard/BountyTaskPanel.qml`
- `qmlcomponents/qml/taskboard/BountyTaskSetupPanel.qml`
- `qmlcomponents/qml/taskboard/HuntingTaskRewardPurchaseConfirmationDialog.qml`
- `qmlcomponents/qml/taskboard/MonsterKillTask.qml`
- `qmlcomponents/qml/taskboard/MonsterKillTaskPanel.qml`
- `qmlcomponents/qml/taskboard/TaskboardDialog.qml`
- `qmlcomponents/qml/taskboard/TaskboardRewardShopDialogTab.qml`
- `qmlcomponents/qml/taskboard/TaskboardShopOffer.qml`

## Default configuration

**Changed (2)**

- `clientoptions.json`
- `config.ini`

## Contract classes

**Added (4)**

- `tibia::gamewindow::TRewardMonthDialogController`
- `tibia::rewardmonth::TRewardMonthListModel`
- `tibia::rewardmonth::TRewardMonthProtocolMessageHandler`
- `tibia::rewardmonth::TRewardMonthStorage`

## Contract members

**Changed (52)**

- `tibia::authentication::TAuthenticationProcessController: + slot void onSMSServiceDisabled()`
- `tibia::authentication::TLoginConfirmationCodeRequestUploader: + signal void smsServiceDisabled()`
- `tibia::dailyreward::TDailyRewardStorage: - signal void bountyTaskRerollTokenCountChanged()`
- `tibia::gamewindow::TBountyTasksController: + invokable bool isAtRerollTokenLimit()`
- `tibia::gamewindow::TBountyTasksController: + invokable void claimRerollTokenAction()`
- `tibia::gamewindow::TBountyTasksController: + property QString noClaimRerollTokenReason`
- `tibia::gamewindow::TBountyTasksController: + property bool limitOfRerollsReached`
- `tibia::gamewindow::TBountyTasksController: + property int canClaimRerollToken`
- `tibia::gamewindow::TBountyTasksController: - property bool limitOfRerollTokensReached`
- `tibia::gamewindow::TCalendarDialogController: + slot QVariantList getMarkerEventsForDay(QString DateString)`
- `tibia::gamewindow::TCalendarDialogController: - slot QString getSeasonalTooltipForDay(QString DateString)`
- `tibia::gamewindow::TGameWindowController: + property QVariantList eventsScheduleCurrentMarkerEvents`
- `tibia::gamewindow::TGameWindowController: + property QVariantList eventsScheduleUpcomingMarkerEvents`
- `tibia::gamewindow::TGameWindowController: - property QString eventsScheduleCurrentSeasonalTooltip`
- `tibia::gamewindow::TGameWindowController: - property QString eventsScheduleUpcomingSeasonalTooltip`
- `tibia::gamewindow::TRewardWallDialogController: - property uint bountyTaskRerollTokenCount`
- `tibia::gamewindow::TRewardWallDialogController: - signal void bountyTaskRerollTokenCountChanged()`
- `tibia::gamewindow::TSkillWheelPageController: + signal void prepareToSkipNextOpenForOwnPlayer()`
- `tibia::gamewindow::TSkillWheelPageController: + slot void discardPresetChangesThenSwapPreset()`
- `tibia::gamewindow::TSkillWheelPageController: + slot void savePresetChangesThenSwapPreset()`
- `tibia::gamewindow::TSkillWheelPageController: - signal void preapareToSkipNextOpenForOwnPlayer()`
- `tibia::gamewindow::TSkillWheelPageController: - slot void discardPresetChangesThanSwapPreset()`
- `tibia::gamewindow::TSkillWheelPageController: - slot void savePresetChangesThanSwapPreset()`
- `tibia::gamewindow::TStashDialogController: + property bool hideIsDeliveryTaskItem`
- `tibia::gamewindow::TStashDialogController: + property bool hideIsImbuementIngredient`
- `tibia::gamewindow::TStashDialogController: + signal void flagFilterChanged()`
- `tibia::gamewindow::TStashDialogController: + signal void sortOrderChanged()`
- `tibia::gamewindow::TStashDialogController: + slot void onMarketDialogClosed()`
- `tibia::gamewindow::TStashDialogController: - signal void sortOderChanged()`
- `tibia::gamewindow::TStashDialogController: - slot void onMarketDialogDialogClosed()`
- `tibia::gamewindow::TTaskboardDialogController: + property QString eliteBountyPointsString`
- `tibia::gamewindow::TTaskboardDialogController: + signal void eliteBountyPointsChanged()`
- `tibia::gamewindow::TTaskboardHuntingTaskRewardPurchaseConfirmationDialogController: + property bool paidWithEliteBountyPoints`
- `tibia::gamewindow::TTaskboardShopController: + property int eliteBountyPoints`
- `tibia::gamewindow::TTaskboardShopController: + signal void eliteBountyPointsChanged()`
- `tibia::input: + enum EGameAction::DEPOT_SEARCH_RETRIEVE=276`
- `tibia::input: - enum EGameAction::DEPOT_SERACH_RETRIEVE=276`
- `tibia::protocol::TProtocolMessageQueue: + signal void receivedRewardMonthDialogMessage(tibia::protobuf::protocol::GameserverMessageRewardMonthDialog Message)`
- `tibia::protocol::TProtocolMessageQueue: + slot void sendRewardMonthClaim(tibia::protobuf::protocol::GameclientMessageRewardMonthClaim Message)`
- `tibia::qmlcomponents::TTextHelperQmlService: + invokable QString formatSecondsToShortHoursMinutesTimeString(qlonglong Seconds)`
- `tibia::qmlcomponents::enums: + enum EFlagFilter::Hide=2`
- `tibia::qmlcomponents::enums: + enum EFlagFilter::Ignore=0`
- `tibia::qmlcomponents::enums: + enum EFlagFilter::Show=1`
- `tibia::qmlcomponents::enums: + enum ERewardMonthClaimType::AlreadyClaimed=0`
- `tibia::qmlcomponents::enums: + enum ERewardMonthClaimType::Claimable=2`
- `tibia::qmlcomponents::enums: + enum ERewardMonthClaimType::ClaimableInFuture=3`
- `tibia::qmlcomponents::enums: + enum ERewardMonthClaimType::NotClaimedNotClaimable=1`
- `tibia::taskboard::TTaskboardCurrenciesStorage: + signal void eliteBountyPointsChanged()`
- `tibia::taskboard::TTaskboardCurrenciesStorage: - signal void bountyTaskRerollTokensChanged()`
- `tibia::taskboard::TTaskboardRewardListModel: + enum EShopRewardType::ElitePromotionPoint=5`
- `tibia::taskboard::TTaskboardRewardListModel: + enum EShopRewardType::RerollTokenLimit=7`
- `tibia::taskboard::TTaskboardRewardListModel: + enum EShopRewardType::WeeklyTasksTalisman=6`

## Protocol messages

**Added (2)**

- `client 0x5e`
- `server 0x5a`

## Strings (client.en.qm)

**Added (49)**

- `astral_sources`
- `charinfo_source_reward_month`
- `charinfo_source_reward_month_tooltip`
- `currency_view_elite_bountypoints_tooltip`
- `delivery_task_items`
- `hide`
- `hide_something`
- `iteminfo_market_value`
- `iteminfo_npc_value`
- `iteminfo_value_source_caption`
- `no_claim_reroll_token_reason_tooltip_already_claimed`
- `no_claim_reroll_token_reason_tooltip_no_amount`
- `playerstatus_rewardmonthbonus`
- `playerstatus_rewardmonthbonus_description_tooltip`
- `playerstatus_rewardmonthbonus_name`
- `request_login_confirmation_code_sms_service_disabled`
- `rewardmonth_available_in_caption`
- `rewardmonth_available_until_caption`
- `rewardmonth_claim_reward_text`
- `rewardmonth_confirmationdialog_bonusoverwrite_caption`
- `rewardmonth_confirmationdialog_bonusoverwrite_text`
- `rewardmonth_confirmationdialog_caption`
- `rewardmonth_confirmationdialog_text`
- `rewardmonth_dialog_caption`
- `rewardmonth_experience`
- `rewardmonth_hint_text`
- `rewardmonth_progress`
- `rewardmonth_singlereward_claim`
- `rewardmonth_singlereward_claimable_future_tooltip`
- `rewardmonth_singlereward_claimed`
- `rewardmonth_singlereward_elide`
- `rewardmonth_singlereward_missed`
- `show_something`
- `stash_sort_npc_expensive_on_bottom`
- `stash_sort_npc_expensive_on_top`
- `stash_sort_total_npc_expensive_on_bottom`
- `stash_sort_total_npc_expensive_on_top`
- `taskboard_bounty_task_bestiary_completed_tooltip`
- `taskboard_bounty_task_escalated_tooltip`
- `taskboard_bountypoints_list_separator_format`
- … 9 more

**Removed (13)**

- `battlelist_configure_menuentry_prefix_hide`
- `battlelist_configure_menuentry_prefix_show`
- `context_select_as_secondary_chat`
- `imbuing_required_materials`
- `iteminfo_market_average`
- `iteminfo_pricing_caption`
- `iteminfo_pricing_market`
- `iteminfo_pricing_npc`
- `rewardwall_daily_bounty_task_reroll_token`
- `stash_sort_sell_expensive_on_bottom`
- `stash_sort_sell_expensive_on_top`
- `stash_sort_total_sell_expensive_on_bottom`
- `stash_sort_total_sell_expensive_on_top`

**Changed (8)**

- `damageinput_show_recent_values`
- `iteminfo_custom_value_needs_premium`
- `optionsmenu_colorize_loot_help`
- `partyhunt_set_loot_type_leader`
- `partyhunt_set_loot_type_market`
- `skill_wheel_cooldown_limit_info`
- `taskboard_shop_offer_promotionpoint`
- `taskboard_task_difficulty_tooltip`

## QML overrides to rebase

- `client/overrides/QtQuick/LegacyControls/TableViewOld.qml`: CIP base changed (update the copy, then its `cip-base` sha)
- `client/overrides/qmlcomponents/qml/TibiaComboBox.qml`: CIP base changed (update the copy, then its `cip-base` sha)
- `client/overrides/qmlcomponents/qml/gamewindow.qml`: CIP base changed (update the copy, then its `cip-base` sha)
- `client/overrides/qmlcomponents/qml/taskboard/TaskboardRewardShopDialogTab.qml`: CIP base changed (update the copy, then its `cip-base` sha)
