/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	bitigchi (Emir Sari)
 *	dospuntos (Johan Wagenheim)
 *	fantoro
 *	humdinger (Joachim Seemer)
 *	raefaldhia (Raefaldhi Amartya Junior)
 */
#include <ngui/AppDefs.h>
#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/GridLayout.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MessageFilter.h>
#include <ngui/ScrollView.h>
#include <ngui/SeparatorView.h>
#include <ngui/TextView.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <capitalbe/CBLocale.hpp>
#include <capitalbe/CalendarButton.hpp>
#include <capitalbe/CurrencyBox.hpp>
#include <capitalbe/Database.hpp>
#include <capitalbe/DateBox.hpp>
#include <capitalbe/MsgDefs.hpp>
#include <capitalbe/Preferences.hpp>
#include <capitalbe/ReconcileItem.hpp>
#include <capitalbe/ReconcileWindow.hpp>
#include <capitalbe/TimeSupport.hpp>
#include <capitalbe/Transaction.hpp>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ReconcileWindow"

using namespace ngui;

// clang-format off
enum {
	M_TOGGLE_DEPOSIT = 'tgdp',
	M_TOGGLE_CHARGE,
	M_SET_BALANCES,
	M_FORMAT_AMOUNT,
	M_RECONCILE,
	M_RESET,
	M_AUTORECONCILE
};
// clang-format on

/*
class ReconcileFilter : public BMessageFilter
{
public:
	ReconcileFilter(ReconcileWindow *checkview);
	~ReconcileFilter();
	virtual filter_result Filter(BMessage *msg, BHandler **target);

private:
	ReconcileWindow *fWindow;
};
*/

ReconcileWindow::ReconcileWindow(const gfx::Rect frame, Account* account)
	: BWindow(frame, "", BWindowLook::Titled, BWindowFeel::Normal, BWindowFlag::NotZoomable)
{
	std::string temp;
	fCurrentDate = GetCurrentDate();
	//	AddCommonFilter(new ReconcileFilter(this));

	// NewGUI port: notifications arrive as messages on this window's thread
	SetNotifyTarget(this);

	if (account) {
		temp = B_TRANSLATE("Reconcile:");
		temp += " ";
		temp += account->Name();
		SetTitle(temp);
		gDatabase.AddObserver(this);
	}
	fAccount = account;

	// NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
	AddShortcut(keys::kEscape, BModifier::NoCommand, std::make_unique<BMessage>(kQuitRequested));
	AddShortcut('W', BModifier::Command, std::make_unique<BMessage>(kQuitRequested));
	AddShortcut('Q', BModifier::Command, std::make_unique<BMessage>(kQuitRequested));

	const BFont plainFont = BFont::Plain();

	auto dateLabel
		= std::make_unique<BStringView>("datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
	std::string datestr;
	gDefaultLocale.DateToString(fCurrentDate, datestr);
	// NewGUI port: the boxes send M_NEXT_FIELD … to themselves (their
	// AttachedToWindow()), which pass them on to this window
	auto date = std::make_unique<DateBox>("dateentry", nullptr, datestr.c_str(), nullptr);
	fDate = date.get();

	auto calendarButton = std::make_unique<CalendarButton>(fDate);

	float maxwidth = 0;
	std::string label(B_TRANSLATE("Starting balance"));
	auto opening = std::make_unique<CurrencyBox>(
		"starting", label.c_str(), "", std::make_unique<BMessage>(M_SET_BALANCES));
	fOpening = opening.get();
	fOpening->Validate(true);
	maxwidth = std::max(maxwidth, plainFont.StringWidth(label));

	label = B_TRANSLATE("Ending balance");
	auto closing = std::make_unique<CurrencyBox>(
		"closing", label.c_str(), "", std::make_unique<BMessage>(M_SET_BALANCES));
	fClosing = closing.get();
	fClosing->Validate(true);
	maxwidth = std::max(maxwidth, plainFont.StringWidth(label));

	label = B_TRANSLATE("Bank charges");
	auto charges = std::make_unique<CurrencyBox>(
		"charges", label.c_str(), "", std::make_unique<BMessage>(M_FORMAT_AMOUNT));
	fCharges = charges.get();
	fCharges->Validate(true);
	maxwidth = std::max(maxwidth, plainFont.StringWidth(label));

	label = B_TRANSLATE("Interest earned");
	auto interest = std::make_unique<CurrencyBox>(
		"interest", label.c_str(), "", std::make_unique<BMessage>(M_FORMAT_AMOUNT));
	fInterest = interest.get();
	fInterest->Validate(true);
	maxwidth = std::max(maxwidth, plainFont.StringWidth(label));

	auto depositList = std::make_unique<BListView>("depositlist", BListViewType::SingleSelection);
	fDepositList = depositList.get();
	fDepositList->SetFlags(fDepositList->Flags() | BViewFlag::FullUpdateOnResize);
	fDepositList->SetInvocationMessage(std::make_unique<BMessage>(M_TOGGLE_DEPOSIT));
	auto depScroll = std::make_unique<BScrollView>(
		"fDepScroll", std::move(depositList), BViewFlags{}, false, true);
	fDepScroll = depScroll.get();

	auto chargeList = std::make_unique<BListView>("chargelist", BListViewType::SingleSelection);
	fChargeList = chargeList.get();
	fChargeList->SetFlags(fDepositList->Flags() | BViewFlag::FullUpdateOnResize);
	fChargeList->SetInvocationMessage(std::make_unique<BMessage>(M_TOGGLE_CHARGE));
	auto chargeScroll = std::make_unique<BScrollView>(
		"fChargeScroll", std::move(chargeList), BViewFlags{}, false, true);
	fChargeScroll = chargeScroll.get();

	std::string total;

	gCurrentLocale.CurrencyToString(fDepositTotal, total);
	temp = B_TRANSLATE("Total deposits:");
	temp += " " + total;

	auto depLabel = std::make_unique<BStringView>("deplabel", temp);
	fDepLabel = depLabel.get();
	fDepLabel->SetAlignment(BHorizontalAlignment::Center);
	fDepLabel->SetExplicitSize(gfx::Size{
		plainFont.StringWidth(temp) + plainFont.StringWidth("100.00.000,00"), kSizeUnset});

	gCurrentLocale.CurrencyToString(fChargeTotal, total);
	temp = B_TRANSLATE("Total charges:");
	temp += " " + total;
	auto chargeLabel = std::make_unique<BStringView>("chargelabel", temp);
	fChargeLabel = chargeLabel.get();
	fChargeLabel->SetAlignment(BHorizontalAlignment::Center);
	fChargeLabel->SetExplicitSize(gfx::Size{
		plainFont.StringWidth(temp) + plainFont.StringWidth("100.000.000,00"), kSizeUnset});

	auto reconcile = std::make_unique<BButton>(
		"reconcile", B_TRANSLATE("Reconcile"), std::make_unique<BMessage>(M_RECONCILE));
	fReconcile = reconcile.get();
	auto cancel = std::make_unique<BButton>(
		"cancel", B_TRANSLATE("Cancel"), std::make_unique<BMessage>(kQuitRequested));
	fCancel = cancel.get();
	auto reset = std::make_unique<BButton>(
		"reset", B_TRANSLATE("Reset"), std::make_unique<BMessage>(M_RESET));
	fReset = reset.get();
	auto autoReconcile = std::make_unique<BButton>(
		"autoreconcile", B_TRANSLATE("Quick balance"), std::make_unique<BMessage>(M_AUTORECONCILE));
	fAutoReconcile = autoReconcile.get();

	auto helpButton = std::make_unique<HelpButton>("reconcile.html", nullptr);
	fHelpButton = helpButton.get();

	fAccount->GetLocale().CurrencyToString(fTotal + fDifference, total);
	temp = Format(B_TRANSLATE("Unreconciled total: %s"), total.c_str());
	auto totalLabel = std::make_unique<BStringView>("totallabel", temp);
	fTotalLabel = totalLabel.get();
	fTotalLabel->SetAlignment(BHorizontalAlignment::Center);

	account->DoForEachTransaction(_AddReconcileItems, this);

	fDate->MakeFocus(true);

	// clang-format off
	auto calendarWidget = std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
	BLayoutBuilder::Group<>(calendarWidget.get(), BOrientation::Horizontal, -2)
		.Add(std::move(date))
		.Add(std::move(calendarButton))
		.End();

	// NewGUI port: the label's layout item of each box takes the box
	// (TakeView()); the grid is built in place (no BGridLayoutBuilder)
	auto labelItem = [](std::unique_ptr<BTextControl> control) {
		auto item = control->CreateLabelLayoutItem();
		(void)item->TakeView(std::move(control));
		return item;
	};
	BGridLayout* gridLayout = NULL;

	BLayoutBuilder::Group<>(this, BOrientation::Vertical)
		.SetInsets(kUseDefaultSpacing)
		.AddGrid(kUseDefaultSpacing, 1.0f)
			.GetLayout(&gridLayout)
			.Add(std::move(dateLabel), 0, 0)
			.Add(std::move(calendarWidget), 0, 1)
			.Add(labelItem(std::move(opening)), 1, 0)
			.Add(fOpening->CreateTextViewLayoutItem(), 1, 1)
			.Add(labelItem(std::move(closing)), 2, 0)
			.Add(fClosing->CreateTextViewLayoutItem(), 2, 1)
			.Add(labelItem(std::move(charges)), 3, 0)
			.Add(fCharges->CreateTextViewLayoutItem(), 3, 1)
			.Add(labelItem(std::move(interest)), 4, 0)
			.Add(fInterest->CreateTextViewLayoutItem(), 4, 1)
			.End()
		.Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal, BBorderStyle::Plain))
		.AddGrid(kUseDefaultSpacing, 1.0f)
			.Add(std::move(depLabel), 0, 0)
			.Add(std::move(depScroll), 0, 1)
			.Add(std::move(chargeLabel), 1, 0)
			.Add(std::move(chargeScroll), 1, 1)
			.End()
		.AddGroup(BOrientation::Horizontal)
			.Add(std::move(totalLabel))
			.End()
		.Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal, BBorderStyle::Plain))
		.AddGroup(BOrientation::Horizontal)
			.Add(std::move(autoReconcile))
			.Add(std::move(helpButton))
			.AddGlue()
			.Add(std::move(reset))
			.AddGlue()
			.Add(std::move(cancel))
			.Add(std::move(reconcile))
			.End()
		.End();
	// clang-format on

	for (int32 i = 0; i < gridLayout->CountColumns(); i++)
		gridLayout->SetMinColumnWidth(i, maxwidth);
}


ReconcileWindow::~ReconcileWindow()
{
	// NewGUI port: also here, in case the window goes without QuitRequested()
	gDatabase.RemoveObserver(this);

	prefsLock.Lock();
	(void)gPreferences.SetRect("reconcileframe", Frame());
	prefsLock.Unlock();
}


void
ReconcileWindow::MessageReceived(BMessage* msg)
{
	if (DispatchNotification(msg))
		return;

	int32 index;
	ReconcileItem* selection;
	std::string label, temp;

	switch (msg->what) {
		case M_PREVIOUS_FIELD:
		{
			if (fDate->TextView()->IsFocus())
				fReconcile->MakeFocus(true);
			else if (fOpening->TextView()->IsFocus())
				fDate->MakeFocus(true);
			else if (fClosing->TextView()->IsFocus())
				fOpening->MakeFocus(true);
			else if (fCharges->TextView()->IsFocus())
				fClosing->MakeFocus(true);
			else if (fInterest->TextView()->IsFocus())
				fCharges->MakeFocus(true);
			break;
		}
		case M_NEXT_FIELD:
		{
			if (fDate->TextView()->IsFocus())
				fOpening->MakeFocus(true);
			else if (fOpening->TextView()->IsFocus())
				fClosing->MakeFocus(true);
			else if (fClosing->TextView()->IsFocus())
				fCharges->MakeFocus(true);
			else if (fCharges->TextView()->IsFocus())
				fInterest->MakeFocus(true);
			else if (fInterest->TextView()->IsFocus())
				fDepositList->MakeFocus(true);

			break;
		}
		case M_RECONCILE:
		{
			_ApplyChargesAndInterest();

			int32 i;
			ReconcileItem* item;
			for (i = 0; i < fDepositList->CountItems(); i++) {
				item = (ReconcileItem*)fDepositList->ItemAt(i);
				if (item->IsReconciled())
					item->SyncToTransaction();
			}

			for (i = 0; i < fChargeList->CountItems(); i++) {
				item = (ReconcileItem*)fChargeList->ItemAt(i);
				if (item->IsReconciled())
					item->SyncToTransaction();
			}

			BMessage notify;
			fAccount->Notify(WATCH_REDRAW | WATCH_ACCOUNT, &notify);
			(void)PostMessage(kQuitRequested);
			break;
		}
		case M_RESET:
		{
			int32 i;
			ReconcileItem* item;
			for (i = 0; i < fDepositList->CountItems(); i++) {
				item = (ReconcileItem*)fDepositList->ItemAt(i);
				if (item->IsReconciled()) {
					item->RevertTransaction();
					fDepositList->InvalidateItem(i);
				}
			}

			for (i = 0; i < fChargeList->CountItems(); i++) {
				item = (ReconcileItem*)fChargeList->ItemAt(i);
				if (item->IsReconciled()) {
					item->RevertTransaction();
					fChargeList->InvalidateItem(i);
				}
			}
			break;
		}
		case M_TOGGLE_DEPOSIT:
		{
			index = fDepositList->CurrentSelection();
			selection = (ReconcileItem*)fDepositList->ItemAt(index);
			if (selection) {
				if (selection->IsReconciled()) {
					selection->SetReconciled(false);
					fDepositTotal -= selection->GetTransaction()->Amount();
					fTotal -= selection->GetTransaction()->Amount();
				} else {
					selection->SetReconciled(true);
					fDepositTotal += selection->GetTransaction()->Amount();
					fTotal += selection->GetTransaction()->Amount();
				}
				fDepositList->InvalidateItem(index);

				fAccount->GetLocale().CurrencyToString(fDepositTotal, label);
				temp = Format(B_TRANSLATE("Total deposits: %s"), label.c_str());
				fDepLabel->SetText(temp);

				fAccount->GetLocale().CurrencyToString(fTotal + fDifference, label);
				temp = Format(B_TRANSLATE("Unreconciled total: %s"), label.c_str());
				fTotalLabel->SetText(temp);

				if ((fTotal + fDifference) == 0)
					fReconcile->SetEnabled(true);
				else
					fReconcile->SetEnabled(false);
			}
			break;
		}
		case M_TOGGLE_CHARGE:
		{
			index = fChargeList->CurrentSelection();
			selection = (ReconcileItem*)fChargeList->ItemAt(index);
			if (selection) {
				if (selection->IsReconciled()) {
					selection->SetReconciled(false);
					fChargeTotal += selection->GetTransaction()->Amount();
					fTotal -= selection->GetTransaction()->Amount();
				} else {
					selection->SetReconciled(true);
					fChargeTotal -= selection->GetTransaction()->Amount();
					fTotal += selection->GetTransaction()->Amount();
				}
				fChargeList->InvalidateItem(index);

				fAccount->GetLocale().CurrencyToString(fChargeTotal, label);
				temp = Format(B_TRANSLATE("Total charges: %s"), label.c_str());
				fChargeLabel->SetText(temp);

				fAccount->GetLocale().CurrencyToString(fTotal + fDifference, label);
				temp = Format(B_TRANSLATE("Unreconciled total: %s"), label.c_str());
				fTotalLabel->SetText(temp);

				if ((fTotal + fDifference) == 0)
					fReconcile->SetEnabled(true);
				else
					fReconcile->SetEnabled(false);
			}
			break;
		}
		case M_SET_BALANCES:
		{
			Fixed fixed, fixed2;
			if (gCurrentLocale.StringToCurrency(std::string(fOpening->Text()).c_str(), fixed)
					!= B_OK
				|| gCurrentLocale.StringToCurrency(std::string(fClosing->Text()).c_str(), fixed2)
					   != B_OK)
				break;

			fDifference = fixed - fixed2;

			gCurrentLocale.CurrencyToString(fTotal + fDifference, label);
			label.insert(0, " ");
			label.insert(0, "Unreconciled total:");
			fTotalLabel->SetText(label);

			if ((fTotal + fDifference) == 0)
				fReconcile->SetEnabled(true);
			else
				fReconcile->SetEnabled(false);

			fOpening->Validate(true);
			fClosing->Validate(true);
			break;
		}
		case M_FORMAT_AMOUNT:
		{
			fCharges->Validate(true);
			fInterest->Validate(true);
			break;
		}
		case M_AUTORECONCILE:
		{
			_AutoReconcile();
			BMessage notify;
			fAccount->Notify(WATCH_REDRAW | WATCH_ACCOUNT, &notify);

			break;
		}
		default:
			BWindow::MessageReceived(msg);
	}
}


void
ReconcileWindow::HandleNotify(const uint64& value, const BMessage* msg)
{
	// NewGUI port: runs on this window's thread (DispatchNotification()), so
	// the window is not locked any more

	// This should prevent a rather spectacular slowdown if the user decides to import some accounts
	// while reconciling. Bizarre and unthinkable, but people is people. :P
	if (value & WATCH_MASS_EDIT) {
		if (IsWatching(WATCH_TRANSACTION)) {
			RemoveWatch(WATCH_ALL);
			AddWatch(WATCH_MASS_EDIT);
		} else
			AddWatch(WATCH_ALL);

		return;
	}

	Account* acc = NULL;
	if ((value & WATCH_ACCOUNT) && (value & WATCH_DELETE)) {
		if (auto item = msg->FindPointer("item"); item.has_value()) {
			acc = static_cast<Account*>(const_cast<void*>(*item));
			if (acc == fAccount)
				(void)PostMessage(kQuitRequested);
		}
	} else if (value & WATCH_TRANSACTION) {
		if (value & WATCH_DELETE) {
			if (auto foundID = msg->FindInt32("id"); foundID.has_value()) {
				uint32 id = static_cast<uint32>(*foundID);
				ReconcileItem* deleteditem;
				BListView* itemlist;

				deleteditem = _FindItemForID(fDepositList, id);
				if (deleteditem)
					itemlist = fDepositList;
				else {
					deleteditem = _FindItemForID(fChargeList, id);
					if (deleteditem)
						itemlist = fChargeList;
					else {
						ShowBug("No list for ID in ReconcileWindow::HandleNotify");
						return;
					}
				}

				// the list gives the item back; dropping it deletes it
				(void)itemlist->RemoveItem(deleteditem);
			}
		} else if (value & WATCH_CREATE) {
			auto accountid = msg->FindInt32("accountid");
			if (!accountid.has_value() || static_cast<uint32>(*accountid) != fAccount->GetID())
				return;

			// NewGUI port: the notification carries the transaction's ID (was
			// a pointer to it in "item")
			TransactionData data;
			if (auto id = msg->FindInt32("id");
				id.has_value()
				&& gDatabase.GetTransaction(
					static_cast<uint32>(*id), static_cast<uint32>(*accountid), data)) {
				auto newitem = std::make_unique<ReconcileItem>(data);

				if (data.Type().TypeCode() == TRANS_DEP)
					_InsertTransactionItem(fDepositList, std::move(newitem));
				else
					_InsertTransactionItem(fChargeList, std::move(newitem));
			}
		}
	}
}


bool
ReconcileWindow::QuitRequested()
{
	gDatabase.RemoveObserver(this);
	return true;
}


void
ReconcileWindow::_ApplyChargesAndInterest()
{
	const std::string date(fDate->Text());
	const std::string charges(fCharges->Text());
	const std::string interests(fInterest->Text());

	Fixed charge;
	if (charges.size() > 0 && gCurrentLocale.StringToCurrency(charges.c_str(), charge) == B_OK) {
		TransactionData chargetrans(fAccount, date.c_str(), "ATM", B_TRANSLATE("Bank charge"),
			charges.c_str(), B_TRANSLATE("Bank charge"), NULL, TRANS_RECONCILED);
		gDatabase.AddTransaction(chargetrans);
	}

	Fixed interest;
	if (interests.size() > 0
		&& gCurrentLocale.StringToCurrency(interests.c_str(), interest) == B_OK) {
		TransactionData interesttrans(fAccount, date.c_str(), B_TRANSLATE("DEP"),
			B_TRANSLATE("Account interest"), interests.c_str(), B_TRANSLATE("Account interest"),
			NULL, TRANS_RECONCILED);
		gDatabase.AddTransaction(interesttrans);
	}
}


bool
ReconcileWindow::_AutoReconcile()
{
	// We are going to attempt to automatically reconcile the account. We will do
	// this by adding up the values of all transactions unreconciled before the
	// statement date. If they balance, we can notify the user that we were successful
	// and we've saved him/her quite a bit of time in finance handling. If not,
	// we can tell the user that it failed and the conditions under which it works.
	time_t statdate = 0;
	int32 i;
	ReconcileItem* item;
	const std::string date(fDate->Text());
	const std::string charges(fCharges->Text());
	const std::string interests(fInterest->Text());

	if (gDefaultLocale.StringToDate(date.c_str(), statdate) != B_OK) {
		// Do we have an empty date box?
		if (date.empty()) {
			ShowAlert(B_TRANSLATE("Date is missing"),
				B_TRANSLATE("You need to enter the date for the statement to 'Quick balance'."));
			return false;
		}
	}

	Fixed dep, chrg, chk, bankchrg, interest;
	std::vector<ReconcileItem*> list;

	if (charges.size() > 0) {
		if (gCurrentLocale.StringToCurrency(charges.c_str(), bankchrg) == B_OK)
			bankchrg.Invert();
		else {
			ShowAlert(B_TRANSLATE("CapitalBe didn't understand the amount for 'Bank charges'"),
				B_TRANSLATE("There may be a typo or the wrong kind of currency symbol "
							"for this account."));
			return false;
		}
	}

	if (interests.size() > 0) {
		if (gCurrentLocale.StringToCurrency(interests.c_str(), interest) != B_OK) {
			ShowAlert(B_TRANSLATE("CapitalBe didn't understand the amount for 'Interest earned'"),
				B_TRANSLATE("There may be a typo or the wrong kind of currency symbol "
							"for this account."));
			return false;
		}
	}

	for (i = 0; i < fDepositList->CountItems(); i++) {
		item = (ReconcileItem*)fDepositList->ItemAt(i);
		if (item->GetTransaction()->Date() >= statdate)
			break;

		if (!item->IsReconciled()) {
			dep += item->GetTransaction()->Amount();
			list.push_back(item);
		}
	}

	for (i = 0; i < fChargeList->CountItems(); i++) {
		item = (ReconcileItem*)fChargeList->ItemAt(i);
		if (item->GetTransaction()->Date() >= statdate)
			break;

		if (!item->IsReconciled()) {
			chrg += item->GetTransaction()->Amount();
			list.push_back(item);
		}
	}

	if (dep + chk + chrg + bankchrg + interest + fDifference == 0) {
		for (ReconcileItem* reconciled : list)
			reconciled->SetReconciled(true);
		_ApplyChargesAndInterest();
		ShowAlert(
			B_TRANSLATE("Success!"), B_TRANSLATE("Quick balance successful!"), BAlertType::Idea);
		(void)PostMessage(kQuitRequested);
		return true;
	}

	ShowAlert(B_TRANSLATE("Couldn't Quick balance"),
		B_TRANSLATE("Quick balance failed. This doesn't mean "
					"that you did something wrong - it's just that 'Quick balance' works on "
					"simpler cases in balancing an account than this one. Sorry."));
	return false;
}


ReconcileItem*
ReconcileWindow::_FindItemForID(BListView* target, const uint32& id)
{
	for (int32 i = 0; i < target->CountItems(); i++) {
		ReconcileItem* temp = (ReconcileItem*)target->ItemAt(i);
		if (temp->GetTransaction()->GetID() == id)
			return temp;
	}
	return NULL;
}


void
ReconcileWindow::_InsertTransactionItem(BListView* target, std::unique_ptr<ReconcileItem> item)
{
	TransactionData* itemdata = item->GetTransaction();

	for (int32 i = 0; i < target->CountItems(); i++) {
		ReconcileItem* temp = (ReconcileItem*)target->ItemAt(i);
		TransactionData* tempdata = temp->GetTransaction();

		if (itemdata->Date() < tempdata->Date()
			|| (itemdata->Date() == tempdata->Date()
				&& strcmp(itemdata->Payee(), tempdata->Payee()) < 1)) {
			target->AddItem(std::move(item), i);
			return;
		}
	}

	target->AddItem(std::move(item));
}


void
_AddReconcileItems(const TransactionData& data, void* ptr)
{
	if (data.Status() == TRANS_RECONCILED)
		return;

	ReconcileWindow* win = (ReconcileWindow*)ptr;

	switch (data.Type().TypeCode()) {
		case TRANS_DEP:
		{
			win->fDepositList->AddItem(std::make_unique<ReconcileItem>(data));
			break;
		}

		case TRANS_ATM:
		case TRANS_XFER:
		default:
		{
			win->fChargeList->AddItem(std::make_unique<ReconcileItem>(data));
			break;
		}
	}
}

/*
ReconcileFilter::ReconcileFilter(ReconcileWindow *win)
 : BMessageFilter(B_PROGRAMMED_DELIVERY, B_ANY_SOURCE,B_KEY_DOWN),
	fWindow(win)
{
}

ReconcileFilter::~ReconcileFilter()
{
}

filter_result ReconcileFilter::Filter(BMessage *msg, BHandler **target)
{
	int32 mod;
	if(msg->FindInt32("modifiers",&mod)==B_OK)
	{
		if( (mod & B_COMMAND_KEY) || (mod & B_COMMAND_KEY) ||
			(mod & B_OPTION_KEY) )
			return B_DISPATCH_MESSAGE;
	}

	BView *v=dynamic_cast<BView*>(*target);
	if(!v || strcmp("_input_",v->Name())!=0)
		return B_DISPATCH_MESSAGE;

	BTextControl *text = dynamic_cast<BTextControl*>(v->Parent());
	if(!text)
		return B_DISPATCH_MESSAGE;

	if(text==fWindow->fDate)
	{
		int32 rawchar;
		msg->FindInt32("raw_char",&rawchar);
//		if(rawchar==B_ENTER)
//		{
//			fWindow->PostMessage(M_NEXT_FIELD);
//			return B_SKIP_MESSAGE;
//		}

		// Weed out navigation keys
		if(rawchar<32 && rawchar!=B_PAGE_UP && rawchar!=B_PAGE_DOWN)
			return B_DISPATCH_MESSAGE;

		int32 start, end;
		text->TextView()->GetSelection(&start,&end);

		BString string;
		if(rawchar=='+')
		{
			if(strlen(text->Text())>0)
				fWindow->fCurrentDate = IncrementDateByDay(fWindow->fCurrentDate);

			gDefaultLocale.DateToString(fWindow->fCurrentDate,string);
			text->SetText(string.String());
			text->TextView()->SelectAll();
			return B_SKIP_MESSAGE;
		}
		else
		if(rawchar=='-')
		{
			if(strlen(text->Text())>0)
				fWindow->fCurrentDate = DecrementDateByDay(fWindow->fCurrentDate);
			gDefaultLocale.DateToString(fWindow->fCurrentDate,string);
			text->SetText(string.String());
			text->TextView()->SelectAll();
			return B_SKIP_MESSAGE;
		}
		else
		if(rawchar==B_PAGE_UP)
		{
			if(strlen(text->Text())>0)
			{
				if(mod & B_SHIFT_KEY)
					fWindow->fCurrentDate = IncrementDateByYear(fWindow->fCurrentDate);
				else
					fWindow->fCurrentDate = IncrementDateByMonth(fWindow->fCurrentDate);
			}
			gDefaultLocale.DateToString(fWindow->fCurrentDate,string);
			text->SetText(string.String());
			text->TextView()->SelectAll();
			return B_SKIP_MESSAGE;
		}
		else
		if(rawchar==B_PAGE_DOWN)
		{
			if(strlen(text->Text())>0)
			{
				if(mod & B_SHIFT_KEY)
					fWindow->fCurrentDate = DecrementDateByYear(fWindow->fCurrentDate);
				else
					fWindow->fCurrentDate = DecrementDateByMonth(fWindow->fCurrentDate);
			}
			gDefaultLocale.DateToString(fWindow->fCurrentDate,string);
			text->SetText(string.String());
			text->TextView()->SelectAll();
			return B_SKIP_MESSAGE;
		}
	}

	return B_DISPATCH_MESSAGE;
}
*/
