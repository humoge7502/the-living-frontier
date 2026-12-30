# Private-message HUD toast (T-192)

## Feature

When an incoming private message is accepted (not hidden by the local mute list) and the chat
panel is closed, the local HUD shows a transient 5 s toast:

```
PRIVATE MESSAGE from <name>
<message text>
[Enter] opens chat
```

The toast reuses the existing discovery/respawn toast area in `ULFGameHUDWidget` (`ShowPrivateMessageToast`,
5 s) and has a pure `FormatPrivateMessageToast` formatter. `ULFChatWidget::ReceivePrivateMessage` now
returns false for an incoming line hidden by local mute and true otherwise. `ALFPlayerController::ClientPrivateMessage_Implementation`
shows the toast only for accepted incoming PMs while `!ChatWidget->IsChatOpen()`, resolving the HUD via
`GetHUD()` -> `ALFLandingHUD::GetHUDWidget()`. Outgoing sender echoes and notices do not toast.

## Verification

- Build: Win64 Development, `-NoUBA`, exe **13:44:04** (first attempt failed `LNK1104` because the other
  agent's headless `LivingFrontier` process held the exe; after it exited, the build succeeded at 13:44:04).
- Full Unreal automation: **13/13 Success**, including `LivingFrontier.UI.PrivateMessageToast`; log
  `.git/private_toast_automation.log`. The formatter test checks sender, trimmed text and the `[Enter] opens chat`
  hint. The HUD wiring itself is compile-verified; the automation test covers the pure formatter, not a rendered widget.
- Build tree caveat: the tree also held the other agent's uncommitted world/backend WIP; the exe therefore includes
  unrelated concurrent changes, but no chat/world source was changed in this task.
- 2-client harness on exe 13:44:04 was not rerun: the terrain/world WIP was unchanged (`LandingBasin.umap` 12:55:04,
  `SM_BasinTerrain.uasset` 12:54:09) and T-190's run on exe 12:57:57 was 17/27 with pawns falling through the terrain
  (T-186/T-189/T-190). The latest passing harness remains T-182 on exe 11:22:13 (27/27 including the private-message
  wire gate). T-186's `/reply` automation remains 12/12 on exe 12:09:48.
- When the terrain collision is fixed and the world WIP is committed, rebuild and rerun the 2-client harness; this
  also gives a runtime check of the HUD toast path if the chat probe opens the widget.

## Limits

The toast is transient text only (5 s); there is no unread count, badge, persistence or dedicated sound, and no
toast if the HUD widget is unavailable or chat is open. Muted senders' private messages are suppressed. The
HUD message text is not wrapped/truncated beyond the chat relay's 160-character limit. The notification is local to
the receiving client and is not persisted or replayed after reconnect.
## Harness follow-up (T-194)
- After the other agent's spawn-pad fix and exe 13:59:24, the 2-client 100 s harness passed **27/27 gates**, including the private-message wire gate; T-192's harness gate is cleared. Report \2026-12-30-private-message-reply-terrainfix.md\. The toast's pure formatter is covered by the 13/13 automation run; a rendered-widget screenshot check is still not included.