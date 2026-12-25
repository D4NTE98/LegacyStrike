
CREATE TABLE IF NOT EXISTS ls_friends (
 account_id BIGINT UNSIGNED NOT NULL,
 friend_id BIGINT UNSIGNED NOT NULL,
 requested_by BIGINT UNSIGNED NOT NULL,
 status ENUM('pending','accepted','declined','blocked') NOT NULL DEFAULT 'pending',
 created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
 updated_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
 PRIMARY KEY (account_id, friend_id),
 KEY idx_ls_friends_friend (friend_id, status),
 FOREIGN KEY (account_id) REFERENCES ls_accounts(id) ON DELETE CASCADE,
 FOREIGN KEY (friend_id) REFERENCES ls_accounts(id) ON DELETE CASCADE,
 FOREIGN KEY (requested_by) REFERENCES ls_accounts(id) ON DELETE CASCADE,
 CHECK (account_id < friend_id),
 CHECK (requested_by = account_id OR requested_by = friend_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
