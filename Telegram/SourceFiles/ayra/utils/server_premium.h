// This file is part of AyraGram Desktop.
//
// Local Premium opens what the app itself locks. Some things are checked by
// the server, there we need to know if the account really has Premium.
#pragma once

#include "data/data_user.h"
#include "main/main_session.h"

namespace Ayra {

[[nodiscard]] inline bool ServerPremium(not_null<Main::Session*> session) {
	return (session->user()->flags() & UserDataFlag::Premium);
}

[[nodiscard]] inline rpl::producer<bool> ServerPremiumValue(
		not_null<Main::Session*> session) {
	return session->user()->flagsValue(
	) | rpl::map([](UserData::Flags::Change change) {
		return bool(change.value & UserDataFlag::Premium);
	}) | rpl::distinct_until_changed();
}

} // namespace Ayra
