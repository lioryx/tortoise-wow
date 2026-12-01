CREATE TABLE IF NOT EXISTS `character_camping_cooldown` (
  `guid` INT UNSIGNED NOT NULL,
  `next_place_time` BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
