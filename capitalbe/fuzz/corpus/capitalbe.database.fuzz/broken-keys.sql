UPDATE accountlist SET name = NULL;
UPDATE categorylist SET name = NULL;
INSERT INTO accountlist VALUES (0, 'Twin', 'Bank', 'Open');
UPDATE transactionlist SET transid = 4294967295;
UPDATE account_0 SET transid = -1;
