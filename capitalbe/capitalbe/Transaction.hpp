/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	humdinger (Joachim Seemer)
 */
#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <capitalbe/Category.hpp>
#include <capitalbe/Fixed.hpp>

#include <string>

class Account;

#define TRANS_OPEN 0
#define TRANS_CLEARED 1
#define TRANS_RECONCILED 2

// clang-format off
enum {
	TRANS_ATM = 0,
	TRANS_XFER,
	TRANS_DEP,
	TRANS_OTHER,
	TRANS_INIT
};

typedef enum {
	SCHEDULED_MONTHLY = 0,
	SCHEDULED_WEEKLY,
	SCHEDULED_QUARTERLY,
	SCHEDULED_ANNUALLY,
	SCHEDULED_UNKNOWN
} TransactionInterval;
// clang-format on

class TransactionType {
public:
	TransactionType(const char* data) { SetType(data); }

	void SetType(const char* data);
	const char* Type() const { return fTypeData.c_str(); }
	uint8 TypeCode() const { return fTypeCode; }

private:
	uint8 fTypeCode;
	std::string fTypeData;
};

class Transaction {
public:
	Transaction();

	void SetID(const time_t& id) { fID = id; }
	time_t GetID() const { return fID; }

private:
	bigtime_t fID;
};

#endif	// TRANSACTION_H
